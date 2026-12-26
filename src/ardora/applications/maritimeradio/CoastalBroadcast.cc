// SPDX-License-Identifier: LGPL-3.0-or-later

#include <memory>
#include <set>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "ardora/applications/maritimeradio/CoastalNotice.h"

namespace inet::maritimeradio {

namespace {

simtime_t duration(bool navdat, const NoticeBytes& bytes)
{
    return SimTime(navdat ? NAVDAT_FRAME_MS : navtexDurationMs(bytes), SIMTIME_MS);
}

} // namespace

class CoastalBroadcast : public cSimpleModule
{
  private:
    cMessage *next = nullptr;
    bool navdat = false;
    int broadcast = 0;
    int packetCount = 0;
    size_t index = 0;
    std::vector<NoticeBytes> packets;
    simtime_t occupied;
    simtime_t start;

  protected:
    void initialize() override
    {
        navdat = par("service").stdstringValue() == "NAVDAT";
        auto destination = par("destination").intValue();
        auto number = par("messageNumber").intValue();
        auto count = par("broadcasts").intValue();
        if (count < 1 || count > 15 || par("startTime").doubleValue() < 0 ||
            par("interval").doubleValue() <= 0 || !gateSize("radioOut") ||
            (destination && (!navdat || destination < 100000000 || destination > 999999999)) ||
            number < 1 || number > 999)
            throw cRuntimeError("Invalid coastal broadcast schedule, address or message number");
        next = new cMessage("Transmit notice");
        scheduleAt(par("startTime"), next);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg != next)
            throw cRuntimeError("Unexpected broadcast event");
        if (index == 0) {
            start = simTime();
            ++broadcast;
            std::string text = par("text").stdstringValue();
            if (navdat) {
                auto body = navdatWarningBody(par("origin").stdstringValue(), par("writtenUtc").stdstringValue(),
                                              par("authorityReference").stdstringValue(), text);
                packets = encodeNavdat(par("messageNumber"), broadcast, par("destination"), body);
            }
            else
                packets = {encodeNavtex(par("navtexId").stdstringValue(), text)};
            if (broadcast < par("broadcasts").intValue() &&
                duration(navdat, packets.front()) * static_cast<int>(packets.size()) > simtime_t(par("interval")))
                throw cRuntimeError("Notice exceeds the interval between broadcasts");
        }
        auto& bytes = packets[index];
        auto airtime = duration(navdat, bytes);
        auto data = makeShared<BytesChunk>(bytes);
        for (int i = 0; i < gateSize("radioOut"); ++i) {
            auto packet = new Packet(navdat ? "NAVDAT 500 kHz" : "NAVTEX 518 kHz", data);
            packet->setKind(navdat);
            sendDelayed(packet, airtime, "radioOut", i);
        }
        EV_INFO << "Transmission " << broadcast << " packet " << index + 1 << "/" << packets.size()
                << " airtime " << airtime << endl;
        occupied += airtime;
        ++packetCount;
        if (++index < packets.size())
            scheduleAfter(airtime, next);
        else if (broadcast < par("broadcasts").intValue()) {
            index = 0;
            scheduleAt(start + simtime_t(par("interval")), next);
        }
    }

    void finish() override
    {
        recordScalar("broadcastsStarted", broadcast);
        recordScalar("packetsSent", packetCount);
        recordScalar("offeredAirtime", occupied);
    }

  public:
    ~CoastalBroadcast() override { cancelAndDelete(next); }
};

Define_Module(CoastalBroadcast);

class CoastalReceiver : public cSimpleModule
{
  private:
    bool navdat = false;
    NavdatReception navdatFile;
    std::set<std::pair<std::string, std::string>> seen;
    int packets = 0;
    int outside = 0;
    int lost = 0;
    int invalid = 0;
    int filtered = 0;
    int duplicate = 0;
    int accepted = 0;
    int deliveredBytes = 0;
    simtime_t firstComplete = -1;
    std::string status;
    std::string areas;
    std::string subjects;
    std::string exclusions;

    void accept(const CoastalNotice& notice)
    {
        bool overrideFilters = !navdat && notice.id.substr(2) == "00";
        if (!overrideFilters) {
            if (navdat) {
                if (notice.destination && notice.destination != par("mmsi").intValue()) {
                    ++filtered;
                    return;
                }
            }
            else {
                if (areas.find(notice.id[0]) != std::string::npos ||
                    subjects.find(notice.id[1]) != std::string::npos) {
                    ++filtered;
                    return;
                }
            }
            if (!seen.emplace(notice.id, notice.text).second) {
                ++duplicate;
                return;
            }
        }
        if (!accepted)
            firstComplete = simTime();
        ++accepted;
        deliveredBytes += notice.text.size();
        status = notice.id + " at " + simTime().str() + " s";
        EV_INFO << "Accepted notice " << notice.id << " text=" << notice.text << endl;
    }

  protected:
    void initialize() override
    {
        navdat = par("service").stdstringValue() == "NAVDAT";
        auto mmsi = par("mmsi").intValue();
        if (mmsi < 100000000 || mmsi > 999999999 || par("enterAt").doubleValue() < 0 ||
            par("losePacket").intValue() < 0 || par("corruptPacket").intValue() < 0)
            throw cRuntimeError("Invalid coastal receiver settings");
        status = "No complete notice";
        if (!navdat) {
            areas = par("excludedAreas").stdstringValue();
            auto requested = par("excludedSubjects").stdstringValue();
            if ((areas + requested).find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::string::npos)
                throw cRuntimeError("Use upper-case letters for NAVTEX exclusions");
            // IMO NAVTEX Manual §5.3.4 protects L in addition to the three
            // subject indicators identified in M.540-2 Annex II §2.1.2.
            for (char subject : requested)
                if (std::string("ABDL").find(subject) == std::string::npos)
                    subjects += subject;
            if (!areas.empty() || !requested.empty()) {
                exclusions = "NAVTEX exclusions, areas=" + (areas.empty() ? "none" : areas) +
                             " subjects=" + (subjects.empty() ? "none" : subjects);
                EV_INFO << exclusions << endl;
            }
        }
    }

    void handleMessage(cMessage *msg) override
    {
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
        if (packet->getKind() != static_cast<int>(navdat))
            throw cRuntimeError("Coastal service mismatch");
        auto bytes = packet->peekDataAsBytes()->getBytes();
        ++packets;
        // A listener joining during reception cannot reconstruct the beginning.
        if (simTime() - duration(navdat, bytes) < simtime_t(par("enterAt"))) {
            ++outside;
            return;
        }
        if (packets == par("losePacket").intValue()) {
            ++lost;
            return;
        }
        if (packets == par("corruptPacket").intValue() && !bytes.empty())
            bytes[0] ^= 1;
        if (navdat) {
            CoastalNotice notice;
            auto result = navdatFile.receive(bytes, notice);
            if (result == NavdatReception::COMPLETE)
                accept(notice);
            else if (result == NavdatReception::INVALID)
                ++invalid;
        }
        else if (auto notice = decodeNavtex(bytes))
            accept(*notice);
        else
            ++invalid;
    }

    void refreshDisplay() const override
    {
        auto label = exclusions.empty() ? status : status + "\n" + exclusions;
        getDisplayString().setTagArg("t", 0, label.c_str());
    }

    void finish() override
    {
        recordScalar("outsideCoverage", outside);
        recordScalar("lostPackets", lost);
        recordScalar("invalidPackets", invalid);
        recordScalar("filteredNotices", filtered);
        recordScalar("duplicates", duplicate);
        recordScalar("acceptedNotices", accepted);
        recordScalar("deliveredBytes", deliveredBytes);
        recordScalar("firstCompleteTime", firstComplete);
    }
};

Define_Module(CoastalReceiver);

} // namespace inet::maritimeradio
