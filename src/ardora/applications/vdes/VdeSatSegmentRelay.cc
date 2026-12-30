// SPDX-License-Identifier: LGPL-3.0-or-later

#include <set>

#include "inet/applications/base/ApplicationBase.h"
#include "ardora/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeSocket.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"

namespace inet::vdes::sat {

using namespace ter;

class VdeSatSegmentRelay : public ApplicationBase, public VdeSocket::Callback
{
  private:
    VdeSocket socket;
    std::set<uint32_t> destinations;

  protected:
    virtual void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            for (int id : cStringTokenizer(par("destinations").stringValue()).asIntVector()) {
                if (id <= 0 || id > 999999999)
                    throw cRuntimeError("Invalid VDE-SAT destination MMSI %d", id);
                destinations.insert(id);
            }
            socket.setOutputGate(gate("socketOut"));
            socket.setServiceProtocol(vdeSatProtocol);
            socket.setCallback(this);
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override { socket.processMessage(message); }
    virtual void handleStartOperation(LifecycleOperation *) override { socket.bind(); }
    virtual void handleStopOperation(LifecycleOperation *) override { socket.destroy(); }
    virtual void handleCrashOperation(LifecycleOperation *) override { socket.destroy(); }

    virtual void socketBound(VdeServiceResult result) override
    {
        if (result != VDE_SUCCESS)
            throw cRuntimeError("Could not bind VDE-SAT segment relay");
    }

    virtual void socketClosed() override {}
    virtual void shortDataReceived(const VdeTerShortData&) override {}

    virtual void segmentReceived(const VdeTerSegmentData& data) override
    {
        const auto destination = data.getDestinationId();
        if (!destinations.count(destination) || !data.getSourceId() || destination == data.getSourceId()) {
            emit(registerSignal("unroutedSegment"), intval_t(destination));
            return;
        }
        // A5-3.13 uses the original source on the second hop. The satellite
        // MAC assigns a new session and fragments for the downlink mode.
        std::vector<uint8_t> payload(data.getPayloadArraySize());
        for (size_t i = 0; i < payload.size(); ++i)
            payload[i] = data.getPayload(i);
        socket.sendSegment(destination, payload, SIMTIME_ZERO, data.getSourceId());
    }

    virtual void sendCompleted(uint64_t, VdeServiceResult result) override
    {
        emit(registerSignal("downlinkResult"), intval_t(result));
    }
};

Define_Module(VdeSatSegmentRelay);

} // namespace inet::vdes::sat
