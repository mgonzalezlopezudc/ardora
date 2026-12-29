// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>

#include <array>
#include <fstream>
#include <vector>

using namespace omnetpp;

namespace inet {

namespace {

constexpr int FRAME_MINUTES = 20;
constexpr int FRAMES_PER_DAY = 72;
constexpr int ATTEMPT_UJ = 1500;

struct Flag : cPacket
{
    int frame, site, holdMinutes;
    bool corrupt;

    Flag(int frame, int site, int holdMinutes, bool corrupt) :
        cPacket("high"), frame(frame), site(site), holdMinutes(holdMinutes), corrupt(corrupt)
    {
        setByteLength(120);
    }
};

// One instance per policy. Updates are driven by packet reception alone.
// Keep the site ordering of VIII's witness selection, including diagonals.
struct Detector
{
    enum Rule { PAIR, TRIPLE, ADAPTIVE };
    std::array<int, 64> latest;
    std::array<bool, 64> persistent{};
    int lastWarning = -120;

    Detector() { latest.fill(-100); }

    void observe(int now, int site, int frame, Rule rule, std::ostream& trace)
    {
        if (frame <= latest[site])
            return;
        persistent[site] = latest[site] == frame - 1;
        latest[site] = frame;
        if (now - frame * FRAME_MINUTES > 40 || now - lastWarning < 120)
            return;

        std::vector<int> members{site};
        for (int other = 0; other < 64; ++other) {
            if (other != site && abs(other % 8 - site % 8) <= 1 && abs(other / 8 - site / 8) <= 1
                    && now - latest[other] * FRAME_MINUTES <= 40)
                members.push_back(other);
        }
        if (members.size() < 2)
            return;
        const int peer = members[1];
        const char *reason;
        if (rule == PAIR) {
            reason = "pair";
            members.resize(2);
        }
        else if (members.size() >= 3) {
            reason = "triple";
            members.resize(3);
        }
        else if (rule == ADAPTIVE && persistent[site] && persistent[peer] && latest[peer] == frame
                 && now - (frame - 1) * FRAME_MINUTES <= 40)
            reason = "persistent";
        else
            return;

        lastWarning = now;
        const char *names[] = {"pair", "triple", "adaptive"};
        trace << names[rule] << " " << now << " " << reason;
        for (int member : members)
            trace << " " << member << " " << latest[member];
        trace << "\n";
    }
};

} // namespace

class SectorTraffic : public cSimpleModule
{
    std::array<int, 64> spentUJ{};
    int day = -1;
    int offered = 0, denied = 0, radioUJ = 0;

    void initialize() override
    {
        std::ifstream input(par("workload").stringValue());
        if (!input)
            throw cRuntimeError("Cannot read sector workload");
        int frame, site, hold;
        bool corrupt;
        while (input >> frame >> site >> corrupt >> hold) {
            if (site < 0 || site >= 64 || frame < 0 || frame >= 30 * FRAMES_PER_DAY || hold < 0)
                throw cRuntimeError("Invalid flag");
            scheduleAt(frame * FRAME_MINUTES * 60, new Flag(frame, site, hold, corrupt));
        }
        if (!input.eof())
            throw cRuntimeError("Malformed sector workload");
    }

    void handleMessage(cMessage *msg) override
    {
        auto flag = check_and_cast<Flag *>(msg);
        ++offered;
        if (day != flag->frame / FRAMES_PER_DAY) {
            day = flag->frame / FRAMES_PER_DAY;
            spentUJ.fill(0);
        }
        auto& spent = spentUJ[flag->site];
        if (spent + ATTEMPT_UJ > getParentModule()->par("allowanceUJ").intValue()) {
            ++denied;
            delete flag;
            return;
        }
        spent += ATTEMPT_UJ;
        radioUJ += ATTEMPT_UJ;
        // Replay an indexed channel state. Even a corrupted packet occupies
        // the uplink for its full serialization time and costs one attempt.
        auto uplink = gate("uplink", flag->site);
        auto channel = check_and_cast<cDatarateChannel *>(uplink->getTransmissionChannel());
        channel->setPacketErrorRate(flag->corrupt ? 1 : 0);
        send(flag, uplink);
    }

    void finish() override
    {
        recordScalar("offered", offered);
        recordScalar("denied", denied);
        recordScalar("radio_uJ", radioUJ);
    }
};
Define_Module(SectorTraffic);

class WarningGateway : public cSimpleModule
{
    int currentFrame = -1, admitted = 0;
    int failed = 0, dropped = 0;

    void handleMessage(cMessage *msg) override
    {
        auto flag = check_and_cast<Flag *>(msg);
        if (flag->hasBitError()) {
            ++failed;
            delete flag;
            return;
        }
        if (currentFrame != flag->frame) {
            currentFrame = flag->frame;
            admitted = 0;
        }
        if (admitted >= getParentModule()->par("capacity").intValue()) {
            ++dropped;
            delete flag;
            return;
        }
        ++admitted;
        sendDelayed(flag, 60 * flag->holdMinutes, "backhaul");
    }

    void finish() override
    {
        recordScalar("failed", failed);
        recordScalar("dropped", dropped);
    }
};
Define_Module(WarningGateway);

class WarningStation : public cSimpleModule
{
    std::ofstream trace;
    Detector detectors[3];
    int received = 0;

    void initialize() override
    {
        trace.open(par("trace").stringValue());
        if (!trace)
            throw cRuntimeError("Cannot open shore trace");
    }

    void handleMessage(cMessage *msg) override
    {
        auto flag = check_and_cast<Flag *>(msg);
        ++received;
        int now = simTime().inUnit(SIMTIME_S) / 60;
        if (simTime() != now * 60)
            throw cRuntimeError("Arrival off the minute grid");
        trace << "received " << now << " " << flag->site << " " << flag->frame << "\n";
        for (auto rule : {Detector::PAIR, Detector::TRIPLE, Detector::ADAPTIVE})
            detectors[rule].observe(now, flag->site, flag->frame, rule, trace);
        delete flag;
    }

    void finish() override
    {
        trace.close();
        if (!trace)
            throw cRuntimeError("Incomplete shore trace");
        recordScalar("received", received);
    }
};
Define_Module(WarningStation);

} // namespace inet
