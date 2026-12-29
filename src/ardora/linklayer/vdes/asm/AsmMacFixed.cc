// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/vdes/asm/AsmMac.h"

#include <algorithm>

#include "ardora/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"

namespace inet::vdes::asm_ {

namespace {

// M.2092-2 Table 33. A zero code means one block per UTC frame.
constexpr std::array<int, 14> fixedSteps{2250, 30, 45, 50, 75, 90, 125, 150, 225, 250, 375, 450, 750, 1125};

int64_t nextFixedSlot(int64_t earliest, int phase, int step, int span)
{
    const auto offset = ((earliest - phase) % step + step) % step;
    return offset < span ? earliest : earliest + step - offset;
}

int readScheduleField(const cXMLElement& element, const char *name, int min, int max, int fallback = -1)
{
    const auto text = element.getAttribute(name);
    if (text == nullptr && fallback >= 0)
        return fallback;
    char *end = nullptr;
    const auto value = text == nullptr ? -1 : strtol(text, &end, 10);
    if (text == nullptr || text == end || *end != '\0' || value < min || value > max)
        throw cRuntimeError("Invalid ASM fixed schedule attribute '%s' at %s", name, element.getSourceLocation());
    return value;
}

} // namespace

void AsmMac::observeFatdma(const AsmFatdmaMessage& frame, int64_t slot)
{
    const auto source = frame.getSourceId();
    const auto qualified = coordinator->hasNearbyAisBase(source);
    remoteBlocks.erase(std::remove_if(remoteBlocks.begin(), remoteBlocks.end(),
        [slot](const RemoteBlock& block) { return block.expiry + block.span - 1 <= slot; }), remoteBlocks.end());
    for (size_t i = 0; i < frame.getBlocksArraySize(); i++) {
        const auto& wire = frame.getBlocks(i);
        if (wire.channel == 3)
            continue;
        const auto first = slot + wire.offset;
        const auto expiry = slot + wire.timeout * WINDOW_SLOTS;
        const auto step = fixedSteps[wire.increment];
        if (first >= expiry)
            continue;
        remoteBlocks.erase(std::remove_if(remoteBlocks.begin(), remoteBlocks.end(), [&](const RemoteBlock& block) {
            return block.source == source && block.channel == wire.channel && block.step == step &&
                   (first - block.first) % step == 0 && (qualified || !block.qualified);
        }), remoteBlocks.end());
        remoteBlocks.push_back({source, wire.channel, first, expiry, wire.span, step, qualified});
    }
}

bool AsmMac::isFatdmaExcluded(int64_t slot) const
{
    return std::any_of(remoteBlocks.begin(), remoteBlocks.end(), [slot](const RemoteBlock& block) {
        if (!block.qualified || slot < block.first || slot >= block.expiry + block.span - 1)
            return false;
        const auto offset = (slot - block.first) % block.step;
        return offset < block.span && slot - offset < block.expiry;
    });
}

void AsmMac::loadFixedSchedule()
{
    const auto schedule = par("fixedSchedule").xmlValue();
    if (strcmp(schedule->getTagName(), "schedule") != 0)
        throw cRuntimeError("Expected <schedule> for ASM fixedSchedule");
    const auto firstFrame = readScheduleField(*schedule, "firstFrame", 0, INT_MAX, 0);
    fixedStart = int64_t(firstFrame) * WINDOW_SLOTS;
    if (schedule->getAttribute("endFrame") != nullptr) {
        const auto endFrame = readScheduleField(*schedule, "endFrame", 1, INT_MAX);
        if (endFrame <= firstFrame)
            throw cRuntimeError("ASM fixed schedule endFrame must follow firstFrame");
        fixedEnd = int64_t(endFrame) * WINDOW_SLOTS;
        // A distant UTC end still bounds advertised reservations.
        fixedExpiry = clock.timerAtSlot(fixedEnd).value_or(SimTime::getMaxTime());
    }
    for (const auto element : schedule->getChildren()) {
        const auto channel = readScheduleField(*element, "channel", 1, 2) - 1;
        const auto phase = readScheduleField(*element, "slot", 0, WINDOW_SLOTS - 1);
        if (!channelEnabled[channel])
            throw cRuntimeError("ASM fixed schedule uses a disabled channel");
        if (strcmp(element->getTagName(), "block") == 0) {
            const auto span = readScheduleField(*element, "span", 1, 15, 1);
            const auto increment = readScheduleField(*element, "incrementCode", 0, 13, 0);
            if (phase % fixedSteps[increment] + span > fixedSteps[increment])
                throw cRuntimeError("ASM fixed block crosses the end of its configured period");
            fixedBlocks.push_back({channel, phase, span, increment});
        }
        else if (strcmp(element->getTagName(), "advertisement") == 0 && shore && !advertisement) {
            advertisement = FixedBlock{channel, phase, 1, 0};
            advertisementTimeout = readScheduleField(*element, "timeout", 1, 15);
        }
        else
            throw cRuntimeError("ASM fixed schedule expects blocks and at most one shore advertisement");
    }
    if (fixedBlocks.size() > 8 || (advertisement && fixedBlocks.empty()))
        throw cRuntimeError("ASM fixed schedule supports up to eight blocks and advertises at least one");
    for (int slot = 0; slot < WINDOW_SLOTS; slot++) {
        const auto matching = std::count_if(fixedBlocks.begin(), fixedBlocks.end(), [slot](const FixedBlock& block) {
            return nextFixedSlot(slot, block.phase, fixedSteps[block.incrementCode], block.span) == slot;
        });
        if (matching + (advertisement && slot == advertisement->phase) > 1)
            throw cRuntimeError("ASM fixed schedule has overlapping transmit slots");
    }
}

bool AsmMac::hasFixedOpportunity(int64_t slot) const
{
    const auto first = std::max(slot, fixedStart);
    return std::any_of(fixedBlocks.begin(), fixedBlocks.end(), [this, first](const FixedBlock& block) {
        return nextFixedSlot(first, block.phase, fixedSteps[block.incrementCode], block.span) < fixedEnd;
    });
}

void AsmMac::scheduleFixed(int64_t earliest)
{
    if (activeChain) {
        cancelEvent(fixedScheduler);
        return;
    }
    const auto available = std::max({simTime(), quietUntil, occupiedUntil});
    auto current = clock.slotAt(available);
    if (clock.atSlot(current) < available)
        current++;
    const auto first = std::max({earliest, fixedStart, current});
    auto next = fixedEnd;
    if (advertisement)
        next = std::min(next, nextFixedSlot(first, advertisement->phase, WINDOW_SLOTS, 1));
    if (std::any_of(queue.begin(), queue.end(), [](const Submission& request) { return request.fixed; }))
        for (const auto& block : fixedBlocks)
            next = std::min(next, nextFixedSlot(first, block.phase, fixedSteps[block.incrementCode], block.span));
    const auto wake = next < fixedEnd ? clock.timerAtSlot(next) : std::nullopt;
    if (wake)
        rescheduleAt(*wake, fixedScheduler);
    else
        cancelEvent(fixedScheduler);
}

void AsmMac::handleFixedTimer()
{
    const auto slot = clock.slotAt(simTime());
    const auto access = [&](int channel) {
        ageSlots(channel, slot);
        return simTime() >= std::max(quietUntil, occupiedUntil) && isCandidateFree(channel, slot) &&
               !isFatdmaExcluded(slot) && !isMitdmaExcluded(slot) &&
               (!periodicOpportunity || periodicOpportunity->slot != slot) &&
               (shore || transmittedSlots[channel].size() < MAX_ORDINARY_SLOTS) &&
               (coordinator == nullptr || coordinator->getAsmCandidateTier(simTime(), clock.atSlot(slot + 1), true) != 0);
    };
    if (advertisement && slot % WINDOW_SLOTS == advertisement->phase && access(advertisement->channel)) {
        auto message = makeShared<AsmFatdmaMessage>();
        message->setSourceId(sourceId);
        message->setSessionId(nextSessionId % 64);
        const auto expiry = std::min(fixedEnd, slot + advertisementTimeout * WINDOW_SLOTS);
        // A whole-minute timeout must stay within the local schedule's validity.
        const auto timeout = (expiry - slot) / WINDOW_SLOTS;
        if (timeout > 0) {
            for (size_t i = 0; i < fixedBlocks.size(); i++) {
                const auto& block = fixedBlocks[i];
                const auto first = nextFixedSlot(slot + 1, block.phase, fixedSteps[block.incrementCode], 1);
                AsmFatdmaBlock wire;
                wire.channel = block.channel;
                wire.offset = first - slot;
                wire.span = block.span;
                wire.timeout = timeout;
                wire.increment = block.incrementCode;
                message->setBlocks(i, wire);
            }
            if (startTransmission(encodeAsmFatdmaFrame(message), advertisement->channel, slot))
                nextSessionId++;
        }
    }
    else {
        auto request = queue.end();
        for (auto it = queue.begin(); it != queue.end(); it++)
            if (it->fixed && (it->expiry == SIMTIME_ZERO || it->expiry > simTime()) &&
                (request == queue.end() || it->priority > request->priority))
                request = it;
        if (request != queue.end())
            for (const auto& block : fixedBlocks)
                if (nextFixedSlot(slot, block.phase, fixedSteps[block.incrementCode], block.span) == slot && access(block.channel)) {
                    transmit(request, block.channel, slot);
                    break;
                }
    }
    scheduleFixed(slot + 1);
}

} // namespace inet::vdes::asm_
