// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::ais {

using namespace physicallayer;

namespace {

constexpr int NOMINAL_CHANNEL_A = 161975000;
constexpr int NOMINAL_CHANNEL_B = 162025000;
constexpr int REGION_LIFETIME_SECONDS = 86400;

} // namespace

Ptr<AisDataLinkManagement> AisMac::makeShoreReservation(int channel, int64_t slot) const
{
    const auto phase = int(par("shoreSlot").intValue()) % 125;
    const auto toReport = (phase - slot % 125 + 125) % 125;
    const auto toRefresh = (phase + 4 + channel * 2 - slot % 125 + 125) % 125;
    auto message = makeShared<AisDataLinkManagement>();
    message->setMmsi(reporting->getMmsi());
    const auto count = shoreReservations[channel].size() + 2;
    message->setChunkLength(b(((40 + 30 * count + 7) / 8) * 8));
    message->setReservationsArraySize(count);
    auto report = message->getReservations(0);
    report.offset = (toReport == 0 ? 125 : toReport);
    report.slotCount = 1;
    report.timeoutMinutes = 1;
    report.increment = 125;
    message->setReservations(0, report);
    auto refresh = report;
    refresh.offset = (toRefresh == 0 ? 125 : toRefresh);
    message->setReservations(1, refresh);
    for (size_t i = 0; i < shoreReservations[channel].size(); ++i) {
        auto configured = shoreReservations[channel][i];
        const auto period = configured.increment == 0 ? AIS_SLOTS_PER_FRAME : configured.increment;
        configured.offset = (configured.offset % period - frameSlot(slot) % period + period) % period;
        if (configured.offset == 0)
            configured.offset = period;
        message->setReservations(i + 2, configured);
    }
    return message;
}

void AisMac::loadShoreReservations()
{
    const auto shoreSlot = par("shoreSlot").intValue();
    if (shoreSlot < 0 || shoreSlot >= AIS_SLOTS_PER_FRAME)
        throw cRuntimeError("AIS shoreSlot must be within one frame");
    for (auto& blocks : shoreReservations)
        blocks.clear();
    for (const auto node : par("shoreReservations").xmlValue()->getChildrenByTagName("block")) {
        const auto channelText = node->getAttribute("channel");
        const auto channel = channelText && !strcmp(channelText, "A") ? 0 :
            channelText && !strcmp(channelText, "B") ? 1 : -1;
        if (channel < 0 || shoreReservations[channel].size() >= 2)
            throw cRuntimeError("Expected A or B and at most two additional AIS reservation blocks per channel");
        const auto read = [&](const char *name, int min, int max) {
            const auto value = node->getAttribute(name);
            char *end = nullptr;
            const auto field = value ? strtol(value, &end, 10) : -1;
            if (!value || end == value || *end != '\0' || field < min || field > max)
                throw cRuntimeError("Invalid AIS reservation block attribute '%s'", name);
            return uint32_t(field);
        };
        AisReservation block;
        block.offset = read("slot", 0, AIS_SLOTS_PER_FRAME - 1);
        block.slotCount = read("count", 1, 5);
        block.timeoutMinutes = read("lifetime", 1, 7);
        // M.1371-6 Table 15 limits local FATDMA scheduling to half a frame,
        // even though the Message 20 increment occupies eleven bits.
        block.increment = read("increment", 0, AIS_SLOTS_PER_FRAME / 2);
        if (block.increment != 0 && block.increment < block.slotCount)
            throw cRuntimeError("AIS reservation block repeats before it ends");
        shoreReservations[channel].push_back(block);
    }
}

void AisMac::loadCommands()
{
    auto root = par("shoreCommands").xmlValue();
    for (auto node : root->getChildrenByTagName("command")) {
        const auto time = node->getAttribute("time");
        const auto channelText = node->getAttribute("channel");
        const auto data = node->getAttribute("payload");
        if (!time || !channelText || !data)
            throw cRuntimeError("AIS shore commands require time, channel and payload attributes");
        const auto due = SimTime::parse(time);
        const int channel = !strcmp(channelText, "A") ? 0 : !strcmp(channelText, "B") ? 1 : -1;
        const auto count = strlen(data);
        if (channel < 0 || count == 0 || count % 2 != 0)
            throw cRuntimeError("Invalid AIS shore command channel or hexadecimal payload");
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < count; i += 2) {
            if (!std::isxdigit(static_cast<unsigned char>(data[i])) || !std::isxdigit(static_cast<unsigned char>(data[i + 1])))
                throw cRuntimeError("Invalid AIS shore command hexadecimal payload");
            bytes.push_back(std::stoi(std::string(data + i, 2), nullptr, 16));
        }
        Packet packet("AIS shore command", makeShared<BytesChunk>(bytes));
        auto payload = decodeAisPayload(packet);
        if (!payload || (payload->getMessageId() != 10 && payload->getMessageId() != 15 && payload->getMessageId() != 16 &&
                         payload->getMessageId() != 22 && payload->getMessageId() != 23) ||
            payload->getMmsi() != reporting->getMmsi())
            throw cRuntimeError("Invalid AIS shore command type or sender MMSI");
        // M.1371-6 Table 75 reserves codes 12–15. Keep the wire decoder
        // permissive so a receiver can ignore an unsupported assignment.
        if (const auto group = dynamicPtrCast<const AisGroupAssignment>(payload))
            if (group->getReportingInterval() > 11)
                throw cRuntimeError("Reserved AIS Message 23 reporting interval %u", group->getReportingInterval());
        if (due >= simTime())
            commands.push_back({due, channel, payload});
    }
    std::stable_sort(commands.begin(), commands.end(), [](const auto& a, const auto& b) { return a.due < b.due; });
}

int AisMac::getCommandChannel(const Command& command) const
{
    unsigned heardChannels = 0;
    const auto addDestination = [&](uint32_t mmsi) {
        const auto peer = peers.find(mmsi);
        if (mmsi == 0 || peer == peers.end())
            return;
        if (peer->second.frequency == frequencies[0])
            heardChannels |= 1;
        else if (peer->second.frequency == frequencies[1])
            heardChannels |= 2;
    };
    if (const auto assignment = dynamicPtrCast<const AisAssignment>(command.payload)) {
        for (size_t i = 0; i < assignment->getAssignmentsArraySize(); ++i)
            addDestination(assignment->getAssignments(i).destination);
    }
    else if (const auto management = dynamicPtrCast<const AisAddressedChannelManagement>(command.payload)) {
        addDestination(management->getDestination1());
        addDestination(management->getDestination2());
    }
    if (heardChannels == 1)
        return 0;
    if (heardChannels == 2)
        return 1;
    return command.channel;
}

void AisMac::applyAssignment(const AisAssignment& assignment, int channel, int64_t slot)
{
    const auto mmsi = reporting->getMmsi();
    static constexpr int increments[] = {0, 1125, 375, 225, 125, 75, 45};
    bool matched = false;
    for (size_t i = 0; i < assignment.getAssignmentsArraySize(); ++i) {
        const auto& group = assignment.getAssignments(i);
        if (group.destination != mmsi || group.increment >= std::size(increments))
            continue;
        matched = true;
        clearPositionMigration();
        txMode = 0;
        assigned = true;
        assignmentExpiry = SIMTIME_ZERO;
        assignedSlotIncrement = increments[group.increment];
        assignedSlotFrames = 0;
        if (group.increment == 0) {
            const auto reports = std::clamp(((group.offset + 19) / 20) * 20, 20U, 600U);
            assignedInterval = SimTime(600.0 / reports);
            positionChannel = channel;
        }
        else {
            assignedInterval = aisBitTime(assignedSlotIncrement * AIS_BITS_PER_SLOT);
            // Class A retains autonomous slot selection when it already reports faster (A7-3.14).
            if (profile == CLASS_A) {
                const auto effectiveInterval = getReportingInterval();
                if (effectiveInterval < assignedInterval) {
                    assignedSlotIncrement = 0;
                    nominalPosition = std::min(nominalPosition, simTime() + effectiveInterval);
                    continue;
                }
            }
            positionChannel = channel;
            for (int band = 0; band < 2; ++band) {
                auto& releases = retiringSlots[band];
                for (const auto& entry : ownSlots[band])
                    releases.insert(entry.first);
                ownSlots[band].clear();
                if (announcedSlots[band] >= 0)
                    releases.insert(announcedSlots[band]);
            }
            announcedSlots = {-1, -1};
            firstAssignedSlot = slot + group.offset;
            nominalPosition = atSlot(firstAssignedSlot) - aisBitTime(AIS_BITS_PER_SLOT);
            assignedSlotFrames = intuniform(3, 7);
        }
    }
    if (matched && scheduler->isScheduled()) {
        cancelEvent(scheduler);
        schedulePlan(simTime());
    }
}

void AisMac::applyGroupAssignment(const AisGroupAssignment& report)
{
    const auto own = reporting->getMotion();
    if (own.longitude < report.getSouthWestLongitude() * 1000 || own.longitude > report.getNorthEastLongitude() * 1000 ||
        own.latitude < report.getSouthWestLatitude() * 1000 || own.latitude > report.getNorthEastLatitude() * 1000 ||
        report.getMode() > 2 || report.getReportingInterval() > 11)
        return;
    const auto type = report.getStationType();
    if (type != 0 && !((type == 1 && profile == CLASS_A) || (type == 2 && profile != CLASS_A) ||
            (type == 4 && profile == CLASS_B_SO) || (type == 5 && isCarrierSense())))
        return;
    if (report.getShipType() != 0 && report.getShipType() != reporting->getShipType())
        return;
    const auto now = simTime();
    const auto code = report.getReportingInterval();
    if (code == 11 && profile != CLASS_A)
        return;
    const bool retainRate = (code == 9 || code == 10) && assigned;
    const bool startQuietTime = report.getQuietTime() != 0 && quietUntil <= now;
    if (retainRate && !startQuietTime && txMode == report.getMode())
        return;
    clearPositionMigration();
    static constexpr int intervals[] = {0, 600, 360, 180, 60, 30, 15, 10, 5};
    if (!retainRate) {
        if (code < std::size(intervals))
            assignedInterval = SimTime(intervals[code]);
        else if (code == 11)
            assignedInterval = SimTime(2);
        else if (code == 9) {
            assignedInterval = SIMTIME_ZERO;
            for (size_t i = 1; i < std::size(intervals); ++i) {
                if (SimTime(intervals[i]) < positionInterval) {
                    assignedInterval = SimTime(intervals[i]);
                    break;
                }
            }
        }
        else {
            assignedInterval = SIMTIME_ZERO;
            for (int i = std::size(intervals) - 1; i > 0; --i) {
                if (SimTime(intervals[i]) > positionInterval) {
                    assignedInterval = SimTime(intervals[i]);
                    break;
                }
            }
        }
        assignedSlotIncrement = 0;
        assignedSlotFrames = 0;
        assigned = true;
        assignmentExpiry = SIMTIME_ZERO;
    }
    txMode = report.getMode();
    if (startQuietTime)
        quietUntil = now + SimTime(60 * report.getQuietTime());
    else if (!retainRate && isCarrierSense() && assignedInterval > SIMTIME_ZERO)
        nominalPosition = now + SimTime(uniform(0, assignedInterval.dbl()));
    if (scheduler->isScheduled() && applicationAccess == BROADCAST_ITDMA && startQuietTime)
        reconsiderApplicationAccess();
    else if (scheduler->isScheduled()) {
        cancelEvent(scheduler);
        schedulePlan(now);
    }
}

namespace {

// 25 kHz simplex designators from RR Appendix 18 and M.1084-5 Annex 4.
int channelFrequency(int channel)
{
    // M.1371-6 A2-4.1.1 reserves these simplex frequencies for Message 27.
    // Neither leg of a regional pair can carry ordinary AIS traffic there.
    if (channel == 75 || channel == 76 || channel == 1075 || channel == 1076)
        return 0;
    if (channel == 2087)
        return NOMINAL_CHANNEL_A;
    if (channel == 2088)
        return NOMINAL_CHANNEL_B;
    const auto number = channel % 100;
    const bool lower = channel >= 1000 && channel < 1100;
    const bool upper = channel >= 2000 && channel < 2100;
    if (channel == number && (number == 6 || (number >= 8 && number <= 17) ||
            (number >= 67 && number <= 77) || number == 87 || number == 88))
        return number < 60 ? 156000000 + number * 50000 : 156025000 + (number - 60) * 50000;
    if (!lower && !upper)
        return 0;
    if (!((number >= 1 && number <= 28) || (number >= 60 && number <= 88)))
        return 0;
    const auto shipFrequency = number < 60 ? 156000000 + number * 50000 : 156025000 + (number - 60) * 50000;
    return shipFrequency + (upper ? 4600000 : 0);
}

} // namespace

const AisMac::Region *AisMac::findRegion(int longitude, int latitude) const
{
    // At a shared boundary the latest applicable command takes precedence.
    const auto now = simTime();
    for (auto region = regions.rbegin(); region != regions.rend(); ++region)
        if (now - region->received < SimTime(REGION_LIFETIME_SECONDS) &&
            longitude >= region->west * 1000 && longitude <= region->east * 1000 &&
            latitude >= region->south * 1000 && latitude <= region->north * 1000)
            return &*region;
    return nullptr;
}

void AisMac::rememberRegion(int west, int south, int east, int north, int channelA, int channelB, bool power)
{
    const auto first = channelFrequency(channelA);
    const auto second = channelFrequency(channelB);
    if (west < -108000 || east > 108000 || south < -54000 || north > 54000 ||
        west >= east || south >= north || first == 0 || second == 0 || first == second)
        return;
    regions.erase(std::remove_if(regions.begin(), regions.end(), [&](const Region& region) {
        return east > region.west && west < region.east && north > region.south && south < region.north;
    }), regions.end());
    if (regions.size() == 8) {
        auto position = reporting->getMotion();
        if (!hasPosition(position.longitude, position.latitude)) {
            position.longitude = (west + east) * 500;
            position.latitude = (south + north) * 500;
        }
        const auto distance = [&](const Region& region) {
            const auto longitude = std::clamp(position.longitude, region.west * 1000, region.east * 1000);
            const auto latitude = std::clamp(position.latitude, region.south * 1000, region.north * 1000);
            return distanceNm(position.longitude, position.latitude, longitude, latitude);
        };
        regions.erase(std::max_element(regions.begin(), regions.end(), [&](const Region& a, const Region& b) {
            return distance(a) < distance(b);
        }));
    }
    regions.push_back({west, south, east, north, {first, second}, power, simTime()});
    updateRegion();
}

void AisMac::updateRegion()
{
    const auto own = reporting->getMotion();
    const auto known = hasPosition(own.longitude, own.latitude);
    regions.erase(std::remove_if(regions.begin(), regions.end(), [&](const Region& region) {
        if (simTime() - region.received >= SimTime(REGION_LIFETIME_SECONDS))
            return true;
        if (!known)
            return false;
        const auto longitude = std::clamp(own.longitude, region.west * 1000, region.east * 1000);
        const auto latitude = std::clamp(own.latitude, region.south * 1000, region.north * 1000);
        return distanceNm(own.longitude, own.latitude, longitude, latitude) > 500;
    }), regions.end());
    std::array<int, 2> nextFrequencies{NOMINAL_CHANNEL_A, NOMINAL_CHANNEL_B};
    lowPower = false;
    if (const auto region = findRegion(own.longitude, own.latitude)) {
        nextFrequencies = region->frequencies;
        lowPower = region->lowPower;
    }
    if (frequencies != nextFrequencies) {
        const bool migrating = positionMigration || positionMigrationRequested || useMigratedReservations;
        clearPositionMigration();
        if (isCarrierSense())
            samplePower(simTime());
        for (int channel = 0; channel < 2; ++channel) {
            if (frequencies[channel] != nextFrequencies[channel]) {
                receivers[channel]->tune(Hz(nextFrequencies[channel]));
                announcedSlots[channel] = -1;
                if (migrating)
                    ownSlots[channel].clear();
                if (announcedStaticChannel == channel)
                    announcedStaticSlot = -1;
                noiseSamples[channel].clear();
            }
        }
        frequencies = nextFrequencies;
        if (scheduler->isScheduled() && applicationAccess == BROADCAST_ITDMA)
            reconsiderApplicationAccess();
        else if (scheduler->isScheduled() && scheduler->getKind() != PLAN) {
            cancelEvent(scheduler);
            schedulePlan(simTime());
        }
    }
}

} // namespace inet::ais
