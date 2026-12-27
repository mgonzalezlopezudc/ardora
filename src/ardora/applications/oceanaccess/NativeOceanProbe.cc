// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryfleet/Observation.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

class NativeOceanProbe : public cSimpleModule
{
    cMessage *timer = nullptr;
    int sent = 0, arrivals = 0;

    void initialize() override
    {
        if (par("origin").boolValue() && par("offers").intValue() > 0) {
            timer = new cMessage("submit reading");
            scheduleAt(SimTime(par("startTime")), timer);
        }
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == timer) {
            survey::Reading reading{uint32_t(512 - getParentModule()->getIndex()), 1, uint32_t(++sent), 1000000000, 15000};
            auto bytes = reading.encode();
            bytes.resize(par("payloadBytes").intValue(), 0xab);
            auto packet = new Packet("observation");
            packet->insertAtFront(makeShared<BytesChunk>(bytes));
            send(packet, "out");
            if (sent < par("offers").intValue())
                scheduleAfter(SimTime(par("spacing")), timer);
        }
        else {
            std::unique_ptr<Packet> owner(check_and_cast<Packet *>(msg));
            auto bytes = owner->peekDataAsBytes()->getBytes();
            std::string hex;
            for (auto byte : bytes) {
                hex += "0123456789abcdef"[byte >> 4];
                hex += "0123456789abcdef"[byte & 15];
            }
            EV_INFO << "OCEAN received " << getParentModule()->getIndex() << " " << simTime().raw() << " " << hex << endl;
            arrivals++;
        }
    }

    void finish() override
    {
        recordScalar("offers", sent);
        recordScalar("arrivals", arrivals);
    }

  public:
    ~NativeOceanProbe() override { cancelAndDelete(timer); }
};

Define_Module(NativeOceanProbe);

} // namespace inet
