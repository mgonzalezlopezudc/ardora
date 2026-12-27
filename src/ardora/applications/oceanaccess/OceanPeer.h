// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_OCEANPEER_H
#define __ARDORA_OCEANPEER_H

#include <map>
#include "inet/applications/base/ApplicationBase.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

// Common one-hop transport for bounded, single-trial acoustic experiments.
class OceanPeer : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    enum Type : uint8_t {
        BEACON = 1, QUERY, RESPONSE, SLOT, PULSE, REPORT,
        HELLO, ESCAPE, PATH, SAMPLE, RTS, CTS, WARNING, DATA, MU_REF, MU_REPLY, MU_FIT
    };
    struct Frame {
        Type type;
        uint8_t source, destination;
        uint64_t a, b, c;
    };

    static bool isValid(const Frame& frame);
    UdpSocket socket;
    uint8_t id = 0;
    int interfaceId = -1;
    std::map<int, cMessage *> timers;
    bool started = false, active = false;
    int sent = 0, received = 0, malformed = 0;

    virtual void start() = 0;
    virtual void tick(int kind) = 0;
    virtual void accept(const Frame& frame) = 0;
    void transmit(Type type, uint8_t destination = 0, uint64_t a = 0, uint64_t b = 0, uint64_t c = 0);
    void at(int kind, simtime_t when);
    void cancel(int kind);
    void clear();
    void handleStartOperation(LifecycleOperation *) override;
    void handleStopOperation(LifecycleOperation *) override;
    void handleCrashOperation(LifecycleOperation *) override;
    void handleMessageWhenUp(cMessage *message) override;
    void socketDataArrived(UdpSocket *, Packet *) override;
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void socketClosed(UdpSocket *) override;
    void finish() override;

  public:
    ~OceanPeer() override { clear(); }
};

} // namespace inet

#endif
