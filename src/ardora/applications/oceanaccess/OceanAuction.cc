// SPDX-License-Identifier: LGPL-3.0-or-later
#include <map>
#include "ardora/applications/observatoryfleet/Mission.h"
#include "ardora/applications/oceannavigation/Navigation.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

// The fixture has a fixed one-hop domain. Only the authority can issue
// a lease. An isolated vehicle cannot acquire work by timing out.
class OceanAuction : public cSimpleModule
{
    enum Type { CALL = 1, BID, AWARD, ACK, COMPLETE, DECIDE };
    static constexpr int TASK = 42, DOMAIN = 512;
    int vehicle = -1, roster = 1, acceptedEpoch = 0, acknowledged = 0, rejected = 0, late = 0;
    survey::Lease lease;
    std::map<int, survey::Bid> bids;
    cMessage *action = nullptr;
    std::string fault;
    double berthWait = 0;

    void initialize() override
    {
        vehicle = getParentModule()->getIndex();
        fault = par("fault").stdstringValue();
        action = new cMessage("auction action", CALL);
        if (!vehicle)
            scheduleAt(SimTime(3), action);
    }

    void transmit(Type type, int owner, int version, double end)
    {
        MemoryOutputStream out;
        out.writeUint8(type);
        out.writeUint8(roster);
        out.writeUint8(TASK);
        out.writeUint8(owner);
        out.writeUint8(version);
        out.writeUint32Be(std::llround(end * 1000));
        if (type == CALL)
            out.writeUint32Be(20000); // Dock update, 20 s wait in milliseconds.
        else if (type == BID) {
            // Fixed local LBL observations in north/east/down metres.
            // They are independent of simulator mobility and acoustic range.
            double north = 5 * vehicle;
            auto fix = navigation::solve({{{0, 0, 0}, std::hypot(north, 10), .1},
                    {{50, 0, 0}, std::hypot(50 - north, 10), .1},
                    {{0, 50, 0}, std::hypot(north, 50, 10), .1}}, 10, .1);
            if (!fix.valid)
                throw cRuntimeError("Auction input fix rejected");
            double travel = navigation::distance(fix.position, {0, 0, 10}) / 2;
            for (double value : {120., travel, vehicle == 8 ? 12000. : 60000., 150., navigation::norm(fix.sigma), berthWait})
                out.writeUint32Be(std::llround(value * 1000));
        }
        auto packet = new Packet("task control");
        packet->insertAtFront(makeShared<BytesChunk>(out.getData()));
        EV_INFO << "AUCTION send " << vehicle << " " << type << " " << owner << " " << version << " " << end
                << " " << simTime() << endl;
        send(packet, "out");
    }

    void decide()
    {
        if (lease.done)
            return;
        if (lease.epoch) {
            if (simTime().dbl() < lease.end)
                throw cRuntimeError("Premature reassignment");
            bids.erase(lease.owner);
            ++roster;
        }
        auto winner = std::min_element(bids.begin(), bids.end(),
                [](const auto& a, const auto& b) { return a.second.order() < b.second.order(); });
        if (winner == bids.end() || !std::isfinite(winner->second.cost()))
            return;
        if (!lease.award(winner->first, simTime().dbl(), simTime().dbl() + 9))
            throw cRuntimeError("Auction issued overlapping leases");
        transmit(AWARD, lease.owner, lease.epoch, lease.end);
        if (lease.epoch == 1)
            scheduleAt(SimTime(lease.end), action);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == action) {
            switch (action->getKind()) {
                case CALL:
                    transmit(CALL, 0, 0, 7);
                    action->setKind(DECIDE);
                    scheduleAt(SimTime(7), action);
                    break;
                case DECIDE:
                    decide();
                    break;
                case BID:
                    transmit(BID, vehicle, 0, 7);
                    break;
                case COMPLETE:
                    transmit(COMPLETE, vehicle, acceptedEpoch, 0);
                    break;
            }
            return;
        }
        std::unique_ptr<Packet> owner(check_and_cast<Packet *>(msg));
        auto bytes = owner->peekDataAsBytes()->getBytes();
        if (bytes.size() < 13)
            return;
        MemoryInputStream in(bytes);
        auto source = in.readUint32Be();
        if (source > DOMAIN || source < DOMAIN - 8)
            return;
        int sender = DOMAIN - source;
        int type = in.readUint8();
        int generation = in.readUint8();
        if (in.readUint8() != TASK)
            return;
        int nominee = in.readUint8();
        int version = in.readUint8();
        double end = in.readUint32Be() / 1000.;
        auto now = simTime().dbl();
        if (vehicle && !sender && type == CALL && bytes.size() == 17 && generation == roster && now < end) {
            berthWait = in.readUint32Be() / 1000.;
            if (fault == "bid" && vehicle == 1) {
                action->setKind(BID);
                scheduleAt(SimTime(8), action);
            }
            else
                transmit(BID, vehicle, 0, end);
        }
        else if (!vehicle && sender == nominee && type == BID && bytes.size() == 37) {
            if (generation != roster || now >= 7) {
                late++;
                return;
            }
            auto read = [&]() { return in.readUint32Be() / 1000.; };
            survey::Bid bid{sender, read(), read(), read(), read(), read(), read()};
            EV_INFO << "AUCTION bid " << sender << " " << bid.age << " " << bid.travel << " " << bid.reserve
                    << " " << bid.window << " " << bid.error << " " << bid.berthWait << " " << bid.cost() << endl;
            bids.emplace(sender, bid);
        }
        else if (vehicle && !sender && type == AWARD && generation >= roster && version > acceptedEpoch && now < end) {
            roster = generation;
            if (nominee != vehicle && !(fault == "claim" && vehicle == 2 && version == 1))
                return;
            if (fault == "award" && version == 1) {
                EV_INFO << "AUCTION lost " << vehicle << " " << version << endl;
                return;
            }
            acceptedEpoch = version;
            transmit(ACK, vehicle, version, end);
            action->setKind(COMPLETE);
            scheduleAt(SimTime(fault == "late" && version == 1 ? 18 : (version == 1 ? 12 : 21)), action);
        }
        else if (!vehicle && sender == nominee && (type == ACK || type == COMPLETE)) {
            bool valid = generation == roster && lease.valid(sender, version, now);
            if (type == ACK && valid)
                acknowledged = version;
            else if (type == COMPLETE)
                valid = valid && acknowledged == version && lease.complete(sender, version, now);
            EV_INFO << "AUCTION decision " << type << " " << sender << " " << version << " " << valid << " " << now << endl;
            if (!valid)
                rejected++;
        }
    }

    void finish() override
    {
        if (!vehicle) {
            recordScalar("owner", lease.owner);
            recordScalar("version", lease.epoch);
            recordScalar("done", lease.done);
            recordScalar("denied", rejected);
            recordScalar("late", late);
        }
    }

  public:
    ~OceanAuction() override { cancelAndDelete(action); }
};

Define_Module(OceanAuction);

} // namespace inet
