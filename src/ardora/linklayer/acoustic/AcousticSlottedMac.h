// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICSLOTTEDMAC_H
#define __INET_ACOUSTICSLOTTEDMAC_H

#include "inet/linklayer/acking/AckingMac.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Queue and radio lifecycle for no-ACK acoustic transmissions on a common slot grid.
 */
class INET_API AcousticSlottedMac : public AckingMac
{
  protected:
    simtime_t epoch;
    simtime_t slotDuration;
    simtime_t guard;
    int64_t lastSlot = -1;
    int64_t scheduledSlot = -1;
    bool acquiring = false;
    bool transmitting = false;
    bool stopping = false;
    cMessage *accessTimer = nullptr;

    virtual void initialize(int stage) override;
    virtual void handleUpperPacket(Packet *packet) override;
    virtual void handleSelfMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;
    virtual void handleCanPullPacketChanged(const cGate *gate) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void scheduleAccess() = 0;
    virtual bool transmitInSlot() { return true; }
    void scheduleSlot(int64_t slots, int64_t slot);

  public:
    virtual ~AcousticSlottedMac();
};

} // namespace inet

#endif
