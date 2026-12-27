// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_RMAC_H
#define __ARDORA_RMAC_H

#include <map>
#include "ardora/linklayer/oceanmac/OceanService.h"
#include "inet/clock/contract/IClock.h"
#include <optional>
#include "ardora/linklayer/oceanmac/OceanMacTiming.h"
#include "inet/linklayer/base/MacProtocolBase.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Half-duplex, stationary R-MAC. Physical windows use simulation ticks. The optional
 * native service maps the granted DATA instant to a local clock.
 * Only relative intervals cross the channel. The receive path sees a frame
 * when its last bit arrives, while scheduling uses first-bit arrivals.
 */
class INET_API RMac : public MacProtocolBase, public queueing::IActivePacketSink
{
    using Tick = oceanmac::Tick;
    using Window = oceanmac::ProtectedWindow;
    enum Type : uint8_t { ND = 1, ACK_ND, SYN, REV, ACK_REV, DATA, ACK_DATA, GROUP };
    struct Frame {
        Type type = ND;
        MacAddress source, destination, sender;
        uint32_t burst = 0, attempt = 0;
        uint8_t count = 0, index = 0;
        Tick offset = 0, duration = 0;
        uint32_t bitmap = 0;
    };
    struct Neighbor {
        Tick delay = 0;
        Tick firstListen = 0;
        std::optional<Frame> lastAck;
    };
    struct Reservation {
        Frame request;
        Tick start;
        uint32_t received = 0;
    };
    enum Action { DISCOVER, REPLY, ANNOUNCE, SETUP_END, WAKE, R_END, LISTEN_END, TX_END,
                  REQUEST, NOTIFY, OPEN, CLOSE, TRANSMIT, ACKNOWLEDGE, TIMEOUT, REFRESH, CHECK_CLOCK };
    struct Event {
        Action action;
        Frame frame;
    };
    enum State { IDLE, REQUEST_PENDING, WAIT_GRANT, SENDING, WAIT_ACK };
    State state = IDLE;
    IOceanService *native = nullptr;
    IClock *clock = nullptr;
    Tick grantGuard = 0, nominalTx = 0, localTx = 0, refresh = 0, nextRefresh = 0;
    int refreshes = 0, cancelled = 0, overheard = 0;
    MacAddress address;
    physicallayer::IRadio *radio = nullptr;
    cMessage *timer = nullptr;
    std::multimap<Tick, Event> events;
    std::map<MacAddress, Tick> discoveries;
    std::map<MacAddress, Neighbor> neighbors;
    std::vector<Window> exclusions;
    std::map<MacAddress, Frame> requests;
    std::optional<Reservation> reservation;
    std::vector<std::unique_ptr<Packet>> burst;
    std::vector<Tick> offsets;
    Frame request;
    int mtu = 0, maxBurst = 0, retries = 0;
    Tick period = 0, listen = 0, maxPropagation = 0, controlTime = 0, dataTime = 0;
    Tick ndSent = 0, setupEnd = 0, firstListen = 0, cycle = 0, retryAt = 0, collectUntil = 0;
    bool running = false, transmitting = false, listening = false, receivingBurst = false;
    bool carrier = false, decoded = false;
    int sleeps = 0, grants = 0, notifications = 0, excluded = 0, dataSent = 0, delivered = 0;
    int confirmed = 0, failed = 0, timeouts = 0, emptySlots = 0, repeats = 0, busyWindows = 0;

    static Tick now() { return simTime().raw(); }
    void initialize(int stage) override;
    void configureNetworkInterface() override;
    using cListener::finish;
    void finish() override;
    void handleStartOperation(LifecycleOperation *) override;
    void handleStopOperation(LifecycleOperation *) override;
    void handleCrashOperation(LifecycleOperation *) override;
    void handleUpperPacket(Packet *) override;
    void handleLowerPacket(Packet *) override;
    void handleSelfMessage(cMessage *) override;
    using MacProtocolBase::receiveSignal;
    void receiveSignal(cComponent *, simsignal_t, intval_t, cObject *) override;
    void receiveSignal(cComponent *, simsignal_t, const SimTime&, cObject *) override;
    void checkClock();
    void deliver(const Frame& f, Packet *packet);
    void beginSetup();
    void stop();
    void schedule(Action action, Tick when, const Frame& frame);
    void schedule(Action action, Tick when) { schedule(action, when, Frame{}); }
    void service(Event event);
    void updateRadio();
    void transmit(Frame frame, const Packet *payload = nullptr);
    void accept(const Frame& frame, Packet *packet);
    std::vector<Window> protectedWindows(Tick from, Tick until, bool includeReservations) const;
    bool permitted(Tick start, Tick duration, bool notification = false) const;
    std::optional<Tick> controlSlot(const MacAddress& target);
    void makeRequest();
    void selectRequest();
    void acceptGrant(const Frame& frame);
    void closeReservation();
    void acknowledge(const Frame& frame);
    void applyAck(uint32_t bitmap);
    void retry();

  public:
    ~RMac() override;
    queueing::IPassivePacketSource *getProvider(const cGate *gate) override;
    void handleCanPullPacketChanged(const cGate *) override {} // Pull at the next listen-window close.
    void handlePullPacketProcessed(Packet *, const cGate *, bool) override;
};

} // namespace inet
#endif
