// SPDX-License-Identifier: LGPL-3.0-or-later
#include "inet/common/InitStages.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "ardora/applications/maritimevde/MarineBearerEvent.h"

using namespace inet;
class ObservatoryRetryAdapter : public cSimpleModule, public cListener
{
    UdpSocket socket;
    cMessage *timer = nullptr;
    Ptr<const BytesChunk> saved;
    int retained = 0, retries = 0, confirmed = 0;
    simsignal_t handoff = registerSignal("bearerHandoff");
    simsignal_t received = registerSignal("packetReceived");
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override {
        if (stage == INITSTAGE_APPLICATION_LAYER) { socket.bind(2102); return; }
        if (stage != INITSTAGE_LOCAL) return;
        timer = new cMessage("retry timeout");
        socket.setOutputGate(gate("socketOut"));
        getParentModule()->getSubmodule("app", 0)->subscribe(handoff, this);
        getParentModule()->getParentModule()->getSubmodule("shore")->getSubmodule("app", 0)->subscribe(received, this);
    }
    using cListener::receiveSignal;
    void receiveSignal(cComponent *, simsignal_t signal, cObject *obj, cObject *) override {
        if (signal == handoff) {
            auto e = check_and_cast<MarineBearerEvent *>(obj);
            if (e->bearer == marineobservation::BearerId::TER && !saved && retained == 0) {
                saved = dynamicPtrCast<const BytesChunk>(e->wire);
                if (!saved) throw cRuntimeError("Expected observation bytes at terrestrial handoff");
                ++retained;
                scheduleAfter(par("timeout"), timer);
            }
        }
        else if (signal == received && saved && timer->isScheduled()) {
            auto packet = check_and_cast<Packet *>(obj);
            if (packet->peekDataAsBytes()->getBytes() == saved->getBytes()) {
                cancelEvent(timer);
                ++confirmed;
                saved = nullptr;
            }
        }
    }
    void handleMessage(cMessage *msg) override {
        if (msg != timer) { delete msg; return; }
        if (!saved) throw cRuntimeError("Retry without retained observation");
        auto packet = new Packet("retained observation retry");
        packet->insertAtBack(saved);
        socket.sendTo(packet, L3AddressResolver().resolve(par("destination")), par("port"));
        ++retries;
        saved = nullptr;
    }
    void finish() override {
        recordScalar("retained", retained);
        recordScalar("confirmedBeforeTimeout", confirmed);
        recordScalar("retries", retries);
    }
  public:
    ~ObservatoryRetryAdapter() { cancelAndDelete(timer); }
};
Define_Module(ObservatoryRetryAdapter);
