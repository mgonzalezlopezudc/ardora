// SPDX-License-Identifier: LGPL-3.0-or-later
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {
class RoutingProbe : public cSimpleModule
{
    cMessage *timer = nullptr;
    int received = 0, sent = 0;
    std::vector<uint8_t> expected(int index) const {
        if (index == 0) return {0, 1, 0x7f, 0x80, 0xff, 0x42, 0};
        if (index == 1) { std::vector<uint8_t> bytes(192); for (int i = 0; i < 192; ++i) bytes[i] = i; return bytes; }
        return {};
    }
  protected:
    void initialize() override {
        auto sink = getParentModule()->getSubmodule("peer", 3)->getSubmodule("app", 0);
        sink->gate("payloadOut")->connectTo(gate("in"));
        timer = new cMessage("inject payload"); scheduleAt(SimTime(40), timer);
    }
    void handleMessage(cMessage *msg) override {
        if (msg == timer) {
            auto source = getParentModule()->getSubmodule("peer", 0)->getSubmodule("app", 0);
            auto packet = new Packet("probePayload");
            auto bytes = par("oversized").boolValue() ? std::vector<uint8_t>(193, 1) : expected(sent);
            ++sent;
            if (!bytes.empty()) packet->insertAtBack(makeShared<BytesChunk>(bytes));
            sendDirect(packet, source, "payloadIn");
            if (sent < 3) scheduleAt(simTime() + 10, timer);
        }
        else {
            std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
            std::vector<uint8_t> bytes;
            if (packet->getDataLength() != B(0)) bytes = packet->peekDataAsBytes()->getBytes();
            if (received >= 3 || bytes != expected(received))
                throw cRuntimeError("OceanRouting altered the probe payload");
            received++;
            EV_INFO << "ROUTING payload verified " << bytes.size() << endl;
        }
    }
    void finish() override { recordScalar("payloadsReceived", received); }
  public:
    ~RoutingProbe() override { cancelAndDelete(timer); }
};
Define_Module(RoutingProbe);
}
