// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/linklayer/oceanmac/RMac.h"

#include "inet/clock/model/SettableClock.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"

namespace inet {

using namespace physicallayer;
Define_Module(RMac);

namespace {

const Protocol rmacProtocol("rmac", "Acoustic R-MAC research frame");
constexpr int FRAME_BYTES = 54; // Includes CRC, excludes the padded IPv4 payload.
const char *const names[] = {"", "ND", "ACK-ND", "SYN", "REV", "ACK-REV", "DATA", "ACK-DATA", "GROUP"};

bool unicast(const MacAddress& address)
{
    return !address.isMulticast() && !address.isUnspecified();
}

int64_t nextOccurrence(int64_t first, int64_t period, int64_t earliest)
{
    if (first >= earliest)
        return first;
    return first + ((earliest - first - 1) / period + 1) * period;
}

} // namespace

EXECUTE_PRE_NETWORK_SETUP(
    auto group = ProtocolGroup::getInetPhyProtocolGroup();
    if (group->findProtocol(1017))
        throw cRuntimeError("INET PHY protocol number 1017 already registered");
    group->addProtocol(1017, &rmacProtocol);
);

RMac::~RMac()
{
    unsubscribeAll();
    cancelAndDelete(timer);
}

void RMac::initialize(int stage)
{
    MacProtocolBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        address = parseMacAddressParameter(par("address").stringValue());
        auto readTime = [&](const char *name) { return SimTime(par(name)).raw(); };
        period = readTime("period");
        listen = readTime("listen");
        maxPropagation = readTime("maxPropagation");
        if (!unicast(address) || par("mtu").intValue() < 68 || par("mtu").intValue() > UINT16_MAX ||
            par("maxBurst").intValue() < 1 || par("maxBurst").intValue() > 32 ||
            par("maxRetries").intValue() < 0 || par("maxRetries").intValue() >= INT_MAX ||
            period <= 0 || period > INT64_MAX / 64 || listen <= 0 || listen >= period ||
            maxPropagation < 0 || maxPropagation >= (period - listen) / 2 ||
            readTime("phase") < 0 || readTime("phase") >= period)
            throw cRuntimeError("Invalid R-MAC address, queue or timing parameters");
        mtu = par("mtu");
        maxBurst = par("maxBurst");
        retries = par("maxRetries");
        refresh = readTime("refreshInterval");
        grantGuard = readTime("grantGuard");
        if (*par("serviceModule").stringValue())
            native = check_and_cast<IOceanService *>(getModuleByPath(par("serviceModule")));
        if (par("useLocalClock").boolValue()) {
            auto module = check_and_cast<SettableClock *>(getModuleByPath("^.^.clock"));
            module->subscribe(ClockBase::timeChangedSignal, this);
            clock = module;
        }
        if (refresh < 0 || grantGuard < 0 || grantGuard >= listen / 2 ||
                (native && maxBurst != 1) || (clock && !native) || (grantGuard && !clock))
            throw cRuntimeError("Native R-MAC requires single-frame bursts and compatible clock guards");
        auto radioModule = gate(lowerLayerOutGateId)->getPathEndGate()->getOwnerModule();
        radio = check_and_cast<IRadio *>(radioModule);
        radioModule->subscribe(IRadio::receptionStateChangedSignal, this);
        txQueue = getQueue(gate(upperLayerInGateId));
        timer = new cMessage("R-MAC scheduler");
        // Finish a radio reception and its upward delivery before closing a window.
        timer->setSchedulingPriority(1);
    }
    else if (stage == INITSTAGE_LINK_LAYER) {
        auto tx = check_and_cast<const GenericTransmitter *>(radio->getTransmitter());
        auto rate = tx->getBitrate();
        if (rate != bps(par("bitrate").doubleValue()) || !(rate > bps(0)))
            throw cRuntimeError("R-MAC requires a fixed positive radio bitrate");
        auto phy = tx->getPreambleDuration() + (tx->getHeaderLength() / rate).get<s>();
        controlTime = (phy + (b(B(FRAME_BYTES)) / rate).get<s>()).raw();
        dataTime = (phy + (b(B(FRAME_BYTES + mtu)) / rate).get<s>()).raw();
        if (controlTime <= 1 || controlTime > listen / 2 || dataTime > (period - listen - maxBurst + 1) / maxBurst ||
            listen / controlTime > 10000)
            throw cRuntimeError("R-MAC cycle cannot accommodate the configured radio framing");
        if (isUp())
            beginSetup();
    }
}

void RMac::configureNetworkInterface()
{
    networkInterface->setDatarate(par("bitrate"));
    networkInterface->setMacAddress(address);
    networkInterface->setInterfaceToken(address.formInterfaceIdentifier());
    networkInterface->setMtu(mtu);
    networkInterface->setBroadcast(true); // Enable IPv4 address resolution via GlobalArp.
    networkInterface->setMulticast(false);
}

void RMac::beginSetup()
{
    if (running)
        return;
    auto slot = SimTime(par("setupSlot")).raw();
    auto index = par("setupIndex").intValue();
    auto slots = par("setupSlots").intValue();
    if (index < 0 || index >= slots || slots > 1024 || slot <= maxPropagation ||
        slot > INT64_MAX / (4 * slots) || (slot - maxPropagation) / slots < controlTime + 1)
        throw cRuntimeError("R-MAC setup slots must fit discovery replies and propagation");
    Tick round = slot * slots;
    if (refresh) {
        if (refresh < 3 * round || refresh - 3 * round < 16 * period)
            throw cRuntimeError("R-MAC refresh must fit discovery and a reservation");
        nextRefresh = now() + refresh;
        schedule(REFRESH, nextRefresh);
    }
    if (!par("member").boolValue()) {
        running = true;
        radio->setRadioMode(IRadio::RADIO_MODE_SLEEP);
        return;
    }
    Tick local = now() + index * slot;
    setupEnd = now() + 3 * round;
    firstListen = setupEnd + SimTime(par("phase")).raw();
    running = listening = true;
    updateRadio();
    schedule(DISCOVER, local + intrand(slots) * controlTime);
    schedule(REPLY, local + round);
    schedule(ANNOUNCE, local + 2 * round + intrand(slots) * controlTime);
    schedule(SETUP_END, setupEnd);
    schedule(WAKE, firstListen - 1);
}

void RMac::schedule(Action action, Tick when, const Frame& frame)
{
    events.emplace_hint(action == TX_END ? events.lower_bound(when) : events.upper_bound(when), when, Event{action, frame});
    if (!timer->isScheduled() || timer->getArrivalTime().raw() > when)
        rescheduleAt(SimTime::fromRaw(when), timer);
}

void RMac::handleSelfMessage(cMessage *)
{
    while (!events.empty() && events.begin()->first == now()) {
        auto event = events.begin()->second;
        events.erase(events.begin());
        service(event);
    }
    updateRadio();
    if (!events.empty())
        rescheduleAt(SimTime::fromRaw(events.begin()->first), timer);
}

void RMac::updateRadio()
{
    if (transmitting)
        return;
    // A non-addressed candidate must be able to hear the winner forward.
    auto mode = listening || receivingBurst || (native && firstListen) ? IRadio::RADIO_MODE_RECEIVER : IRadio::RADIO_MODE_SLEEP;
    if (radio->getRadioMode() != mode) {
        radio->setRadioMode(mode);
        if (mode == IRadio::RADIO_MODE_SLEEP)
            sleeps++;
    }
}

void RMac::receiveSignal(cComponent *, simsignal_t id, intval_t value, cObject *)
{
    Enter_Method("R-MAC carrier sense");
    if (running && id == IRadio::receptionStateChangedSignal && now() >= cycle && now() < cycle + controlTime &&
        (value == IRadio::RECEPTION_STATE_BUSY || value == IRadio::RECEPTION_STATE_RECEIVING))
        carrier = true;
}

void RMac::service(Event event)
{
    auto f = event.frame;
    switch (event.action) {
        case REFRESH:
            // No new request is admitted near the boundary. An unconfirmed
            // packet stays with the sender until its next discovery.
            events.clear();
            discoveries.clear();
            neighbors.clear();
            requests.clear();
            reservation.reset();
            exclusions.clear();
            running = listening = receivingBurst = false;
            firstListen = retryAt = 0;
            state = IDLE;
            refreshes++;
            beginSetup();
            break;
        case CHECK_CLOCK:
            checkClock();
            break;
        case DISCOVER:
            ndSent = now();
            f.destination.setBroadcast();
            transmit(f);
            break;
        case REPLY: {
            Tick when = now();
            for (const auto& [peer, arrival] : discoveries) {
                f.type = ACK_ND;
                f.destination = peer;
                f.offset = when - arrival;
                schedule(TRANSMIT, when, f);
                when += controlTime + 1;
            }
            break;
        }
        case ANNOUNCE:
            f.type = SYN;
            f.destination.setBroadcast();
            f.offset = firstListen - now();
            transmit(f);
            break;
        case SETUP_END:
            listening = firstListen == now();
            break;
        case WAKE:
            cycle = now() + 1;
            listening = true;
            carrier = decoded = false;
            exclusions.erase(std::remove_if(exclusions.begin(), exclusions.end(),
                [&](const Window& w) { return w.arrival.end <= now(); }), exclusions.end());
            schedule(R_END, cycle + controlTime);
            schedule(LISTEN_END, cycle + listen);
            schedule(WAKE, now() + period);
            break;
        case R_END:
            if (carrier && !decoded) {
                busyWindows++;
                retryAt = std::max(retryAt, cycle + 2 * period);
            }
            break;
        case LISTEN_END:
            listening = false;
            if (nextRefresh && nextRefresh - now() <= 14 * period && requests.empty())
                break;
            if (!requests.empty()) {
                if (now() >= collectUntil)
                    selectRequest();
            }
            else if (!reservation && state == IDLE && now() >= retryAt)
                makeRequest();
            break;
        case TX_END:
            transmitting = false;
            break;
        case REQUEST:
            if (state == REQUEST_PENDING && permitted(now(), controlTime) && !transmitting) {
                transmit(f);
                state = WAIT_GRANT;
                schedule(TIMEOUT, now() + 6 * period, f);
            }
            else
                retry();
            break;
        case NOTIFY:
            if (reservation && reservation->request.source == f.sender && reservation->request.burst == f.burst &&
                reservation->request.attempt == f.attempt) {
                if (!transmitting && permitted(now(), controlTime, true))
                    transmit(f);
                else
                    reservation.reset(); // A subsequent conflicting notification cancels the offer.
            }
            break;
        case OPEN:
            if (reservation && reservation->start - grantGuard == now() + 1)
                receivingBurst = true;
            break;
        case CLOSE:
            if (reservation && reservation->start + reservation->request.duration + grantGuard == now())
                closeReservation();
            break;
        case TRANSMIT:
            if (f.type == ACK_ND)
                transmit(f);
            else if (state == SENDING && f.burst == request.burst && f.attempt == request.attempt) {
                if (!transmitting && permitted(now(), dataTime)) {
                    if (native && !native->prepareDeparture(burst.at(f.index).get())) {
                        burst.clear();
                        request.attempt = 0;
                        state = IDLE;
                        failed++;
                        break;
                    }
                    transmit(f, burst.at(f.index).get());
                    dataSent++;
                }
                if (f.index + 1 == f.count)
                    state = WAIT_ACK;
            }
            break;
        case ACKNOWLEDGE:
            if (!transmitting && permitted(now(), controlTime))
                transmit(f);
            break;
        case TIMEOUT:
            if (((f.type == ACK_REV && state == WAIT_ACK) || (f.type == REV && state == WAIT_GRANT)) &&
                f.burst == request.burst && f.attempt == request.attempt) {
                timeouts++;
                retry();
            }
            break;
    }
}

void RMac::transmit(Frame f, const Packet *payload)
{
    if (transmitting || radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING)
        throw cRuntimeError("Overlapping local R-MAC transmissions");
    MemoryOutputStream out;
    out.writeUint8(1);
    out.writeUint8(f.type);
    out.writeMacAddress(address);
    out.writeMacAddress(f.destination);
    out.writeMacAddress(f.sender);
    out.writeUint32Be(f.burst);
    out.writeUint32Be(f.attempt);
    out.writeUint8(f.count);
    out.writeUint8(f.index);
    out.writeUint64Be(f.offset);
    out.writeUint64Be(f.duration);
    out.writeUint32Be(payload ? payload->getDataLength().get<B>() : f.bitmap);
    if (payload) {
        auto body = payload->peekDataAsBytes();
        out.writeBytes(body->getBytes());
        out.writeByteRepeatedly(0, mtu - body->getBytes().size());
    }
    out.writeUint32Be(crc32_iso_hdlc(out.getData()));
    auto packet = new Packet(names[f.type]);
    packet->insertAtFront(makeShared<BytesChunk>(out.getData()));
    packet->addTag<PacketProtocolTag>()->setProtocol(&rmacProtocol);
    radio->setRadioMode(IRadio::RADIO_MODE_TRANSMITTER);
    transmitting = true;
    sendDown(packet);
    schedule(TX_END, now() + (payload ? dataTime : controlTime));
    EV_INFO << "RMAC tx " << now() << " " << address << " " << names[f.type] << " " << f.destination
            << " " << f.burst << " " << f.attempt << " " << int(f.index) << " " << f.offset
            << " " << f.duration << " " << f.bitmap << endl;
}

void RMac::handleLowerPacket(Packet *packet)
{
    std::unique_ptr<Packet> owner(packet);
    auto protocol = packet->findTag<PacketProtocolTag>();
    if (!running || packet->hasBitError() || !protocol || protocol->getProtocol() != &rmacProtocol ||
        (packet->getDataLength() != B(FRAME_BYTES) && packet->getDataLength() != B(FRAME_BYTES + mtu)))
        return;
    auto body = packet->peekDataAsBytes();
    const auto& bytes = body->getBytes();
    MemoryInputStream in(bytes);
    if (in.readUint8() != 1)
        return;
    Frame f;
    f.type = static_cast<Type>(in.readUint8());
    f.source = in.readMacAddress();
    f.destination = in.readMacAddress();
    f.sender = in.readMacAddress();
    f.burst = in.readUint32Be();
    f.attempt = in.readUint32Be();
    f.count = in.readUint8();
    f.index = in.readUint8();
    f.offset = in.readUint64Be();
    f.duration = in.readUint64Be();
    f.bitmap = in.readUint32Be();
    bool group = native && f.type == GROUP;
    bool monitor = native && f.type == DATA && f.destination != address;
    if (f.type < ND || (f.type > ACK_DATA && !group) || f.source == address || !unicast(f.source) ||
        (f.type == ND || f.type == SYN || group ? !f.destination.isBroadcast() : !monitor && f.destination != address) ||
        f.offset < 0 || f.duration < 0 || (f.type == DATA || group) != (bytes.size() > FRAME_BYTES))
        return;
    if (f.type == DATA || group)
        in.seek(B(bytes.size() - 4));
    if (in.readUint32Be() != crc32_iso_hdlc(bytes.data(), bytes.size() - 4))
        return;
    EV_INFO << "RMAC rx " << now() << " " << address << " " << names[f.type] << " " << f.source
            << " " << f.burst << " " << f.attempt << " " << int(f.index) << endl;
    if (group || monitor) {
        if (f.bitmap && f.bitmap <= unsigned(mtu) && neighbors.count(f.source) && neighbors.at(f.source).firstListen) {
            overheard += monitor;
            deliver(f, packet);
        }
        return;
    }
    accept(f, packet);
}

void RMac::deliver(const Frame& f, Packet *packet)
{
    auto data = new Packet(native ? "R-MAC ocean" : "R-MAC IPv4");
    data->insertAtFront(packet->peekDataAt(B(FRAME_BYTES - 4), B(f.bitmap)));
    auto mac = data->addTag<MacAddressInd>();
    mac->setSrcAddress(f.source);
    mac->setDestAddress(f.destination);
    data->addTag<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());
    data->addTag<PacketProtocolTag>()->setProtocol(native ? &oceanProtocol : &Protocol::ipv4);
    data->addTag<DispatchProtocolReq>()->setProtocol(native ? &oceanProtocol : &Protocol::ipv4);
    sendUp(data);
}

void RMac::accept(const Frame& f, Packet *packet)
{
    if (now() <= setupEnd && f.type <= SYN) {
        if (f.type == ND && discoveries.size() < size_t(par("setupSlots").intValue()))
            discoveries[f.source] = now();
        if (f.type == ACK_ND && now() >= ndSent && f.offset <= now() - ndSent) {
            // Xie and Cui §2.2 includes the control airtime in L.
            Tick delay = (now() - ndSent - f.offset) / 2 - controlTime;
            if (delay >= 0 && delay <= maxPropagation) {
                neighbors[f.source].delay = delay;
                EV_INFO << "RMAC delay " << address << " " << f.source << " " << delay << endl;
            }
        }
        auto it = neighbors.find(f.source);
        if (f.type == SYN && it != neighbors.end() && f.offset <= setupEnd + period) {
            Tick phase = now() - controlTime - it->second.delay + f.offset;
            if (phase >= setupEnd && phase < setupEnd + period)
                it->second.firstListen = phase;
        }
        return;
    }

    auto peer = neighbors.find(f.source);
    if (peer == neighbors.end() || !peer->second.firstListen || f.burst == 0 || f.attempt == 0 ||
        !f.count || f.count > 32 || f.duration < f.count * dataTime || f.duration > period)
        return;
    bool ordinary = listening && now() >= cycle + 2 * controlTime && now() <= cycle + listen;
    auto& neighbor = peer->second;
    if (f.type == REV && ordinary && f.sender == f.source && f.offset >= listen && f.offset <= period - f.duration) {
        if (neighbor.lastAck && neighbor.lastAck->burst == f.burst && neighbor.lastAck->count == f.count) {
            auto ack = *neighbor.lastAck;
            ack.attempt = f.attempt;
            acknowledge(ack);
            repeats++;
        }
        else if (!reservation && state == IDLE && (!neighbor.lastAck || f.burst > neighbor.lastAck->burst)) {
            if (requests.empty())
                collectUntil = cycle + period + listen;
            requests[f.source] = f;
        }
    }
    else if (f.type == ACK_REV && listening && now() == cycle + controlTime &&
             unicast(f.sender) && f.sender != f.source && f.offset >= neighbor.delay + controlTime && f.offset <= 6 * period) {
        decoded = true;
        acceptGrant(f);
    }
    else if (f.type == DATA && receivingBurst && reservation && f.bitmap > 0 && f.bitmap <= unsigned(mtu)) {
        auto& grant = *reservation;
        auto& rev = grant.request;
        if (f.source != rev.source || f.sender != f.source || f.burst != rev.burst || f.attempt != rev.attempt ||
            f.count != rev.count || f.index >= f.count || f.duration != rev.duration ||
            now() - dataTime < grant.start - grantGuard || now() > grant.start + rev.duration + grantGuard ||
            (grant.received & (1u << f.index)))
            return;
        grant.received |= 1u << f.index;
        deliver(f, packet);
        delivered++;
    }
    else if (f.type == ACK_DATA && ordinary && (state == WAIT_ACK || state == WAIT_GRANT) &&
             f.source == request.destination && f.sender == address && f.burst == request.burst &&
             (state == WAIT_ACK || request.attempt > 1) && f.duration == request.duration &&
             f.attempt == request.attempt && f.count == request.count && f.bitmap &&
             (f.count == 32 || f.bitmap < (1u << f.count)))
        applyAck(f.bitmap);
}

std::vector<RMac::Window> RMac::protectedWindows(Tick from, Tick until, bool includeReservations) const
{
    std::vector<Window> result;
    if (includeReservations)
        result = exclusions;
    auto append = [&](Tick first, Tick delay) {
        Tick start = nextOccurrence(first, period, from + delay - controlTime + 1);
        for (; start < until + delay; start += period)
            result.push_back({{start, start + controlTime}, delay});
    };
    append(firstListen, 0);
    for (const auto& [peer, info] : neighbors)
        if (info.firstListen)
            append(info.firstListen, info.delay);
    return result;
}

bool RMac::permitted(Tick start, Tick duration, bool notification) const
{
    if (start < retryAt)
        return false;
    auto windows = notification ? exclusions : protectedWindows(start, start + duration, true);
    if (notification) {
        Tick local = nextOccurrence(firstListen, period, start - controlTime + 1);
        windows.push_back({{local, local + controlTime}, 0});
    }
    return oceanmac::firstAdmissible(start, duration, {start, start + duration}, 0, windows).has_value();
}

std::optional<RMac::Tick> RMac::controlSlot(const MacAddress& target)
{
    const auto& peer = neighbors.at(target);
    Tick earliest = std::max(now(), retryAt);
    Tick window = nextOccurrence(peer.firstListen, period, earliest + peer.delay - listen + controlTime);
    for (int i = 0; i < 3; ++i, window += period) {
        auto windows = protectedWindows(earliest, window + listen - peer.delay, true);
        Tick candidate = earliest;
        std::vector<Tick> available;
        while (auto t = oceanmac::firstAdmissible(candidate, controlTime,
                   {window + controlTime, window + listen}, peer.delay, windows)) {
            available.push_back(*t);
            candidate = *t + controlTime;
        }
        if (!available.empty())
            return available[intrand(available.size())];
    }
    return std::nullopt;
}

void RMac::makeRequest()
{
    if (burst.empty()) {
        while (canDequeuePacket() && int(burst.size()) < maxBurst) {
            auto tag = txQueue->getPacket(0)->findTag<MacAddressReq>();
            if (native && tag && tag->getDestAddress().isBroadcast()) {
                // Group control uses the local listen-window close. Check
                // exclusions before taking the packet out of the queue.
                if (!transmitting && permitted(now(), dataTime)) {
                    std::unique_ptr<Packet> packet(dequeuePacket());
                    if (packet->getTag<PacketProtocolTag>()->getProtocol() != &oceanProtocol ||
                            packet->getDataLength() > B(mtu) || packet->getDataLength().get<b>() % 8)
                        throw cRuntimeError("Invalid native R-MAC group packet");
                    if (native->prepareDeparture(packet.get())) {
                        Frame frame;
                        frame.type = GROUP;
                        frame.destination.setBroadcast();
                        transmit(frame, packet.get());
                    }
                }
                return;
            }
            if (!burst.empty() && (!tag || tag->getDestAddress() != request.destination))
                break;
            handleUpperPacket(dequeuePacket());
        }
    }
    if (burst.empty())
        return;
    if (!neighbors.count(request.destination) || !neighbors.at(request.destination).firstListen ||
            (clock && !native->clockReady())) {
        failed++;
        burst.clear();
        request.attempt = 0;
        return;
    }
    if (request.attempt == 0) {
        if (++request.burst == 0)
            throw cRuntimeError("R-MAC burst identifier exhausted");
        request.type = REV;
        request.sender = address;
        request.count = burst.size();
    }
    request.attempt++;
    if (native && request.attempt > 1)
        EV_INFO << "RMAC renegotiate " << request.burst << " " << request.attempt << endl;
    request.offset = listen;
    // Keep this layout for every cycle. If a new notification conflicts,
    // decline the grant instead of moving a frame outside the advertised slot.
    auto windows = protectedWindows(cycle + listen, cycle + period, false);
    Tick next = cycle + listen;
    offsets.clear();
    for (size_t i = 0; i < burst.size(); ++i) {
        // With positive propagation INET can process an adjacent arrival
        // before closing the previous reception. Leave one tick between them.
        if (i)
            next++;
        auto slot = oceanmac::firstAdmissible(next, dataTime, {cycle + listen, cycle + period}, 0, windows);
        if (!slot) {
            retry();
            return;
        }
        if (*slot != next)
            excluded++;
        offsets.push_back(*slot - cycle - listen);
        next = *slot + dataTime;
    }
    request.duration = next - cycle - listen;
    if (auto slot = controlSlot(request.destination)) {
        state = REQUEST_PENDING;
        schedule(REQUEST, *slot, request);
    }
    else
        retry();
}

void RMac::selectRequest()
{
    auto it = requests.begin();
    std::advance(it, intrand(requests.size()));
    auto selected = it->second;
    requests.clear();
    const auto& sender = neighbors.at(selected.source);
    std::vector<std::pair<MacAddress, Tick>> notices;
    Tick grantAfter = now();
    for (const auto& [peer, info] : neighbors) {
        if (!info.firstListen || peer == selected.source)
            continue;
        Tick mapped = nextOccurrence(info.firstListen - info.delay, period, now());
        notices.emplace_back(peer, mapped);
        grantAfter = std::max(grantAfter, mapped + 2 * (info.delay + controlTime));
    }
    Tick grant = nextOccurrence(sender.firstListen - sender.delay, period, grantAfter);
    notices.emplace_back(selected.source, grant);
    Tick start = nextOccurrence(sender.firstListen + selected.offset + sender.delay, period,
                                grant + 2 * (sender.delay + controlTime));
    // Reserve only if every notice can leave in its mapped R-window.
    for (const auto& [peer, when] : notices) {
        if (!permitted(when, controlTime, true))
            return;
        for (const auto& [other, time] : notices)
            if (other != peer && std::abs(time - when) < controlTime)
                return;
    }
    reservation = Reservation{selected, start};
    for (const auto& [peer, when] : notices) {
        Frame f = selected;
        f.type = ACK_REV;
        f.destination = peer;
        f.offset = start - when;
        schedule(NOTIFY, when, f);
    }
    schedule(OPEN, start - grantGuard - 1);
    schedule(CLOSE, start + selected.duration + grantGuard);
}

void RMac::acceptGrant(const Frame& f)
{
    auto delay = neighbors.at(f.source).delay;
    Tick start = now() - controlTime - delay + f.offset; // At the reserving receiver.
    if (f.sender != address) {
        // The same one-tick receiver turnaround applies to the next control frame.
        exclusions.push_back({{start - grantGuard, start + f.duration + grantGuard + 1}, delay});
        notifications++;
        return;
    }
    Tick transmitAt = start - delay;
    if (state != WAIT_GRANT || f.source != request.destination || f.burst != request.burst ||
        f.attempt != request.attempt || f.count != request.count || f.duration != request.duration ||
        transmitAt < now() || (transmitAt - firstListen) % period != request.offset)
        return;
    for (auto offset : offsets) {
        if (!permitted(transmitAt + offset, dataTime)) {
            retry();
            return;
        }
    }
    grants++;
    state = SENDING;
    if (clock) {
        nominalTx = transmitAt + offsets.front();
        localTx = clock->getClockTime().raw() + nominalTx - now();
        EV_INFO << "RMAC target " << now() << " " << nominalTx << " " << localTx << endl;
        checkClock();
    }
    else for (size_t i = 0; i < burst.size(); ++i) {
        Frame data = request;
        data.type = DATA;
        data.index = i;
        schedule(TRANSMIT, transmitAt + offsets[i], data);
    }
    schedule(TIMEOUT, start + f.duration + 4 * period, f);
}

void RMac::receiveSignal(cComponent *, simsignal_t id, const SimTime&, cObject *)
{
    Enter_Method("R-MAC clock change");
    // SettableClock emits before and after the step. Read the mapping
    // once the correction is complete, including an overdue target.
    if (id == ClockBase::timeChangedSignal && clock && state == SENDING)
        schedule(CHECK_CLOCK, now());
}

void RMac::checkClock()
{
    if (state != SENDING)
        return;
    Tick due = now();
    if (clock->getClockTime().raw() < localTx)
        due = clock->computeSimTimeFromClockTime(SIMTIME_AS_CLOCKTIME(SimTime::fromRaw(localTx))).raw();
    if (!native->clockReady() || due < nominalTx - grantGuard || due > nominalTx + grantGuard) {
        EV_INFO << "RMAC cancel " << now() << " " << (native->clockReady() ? "window" : "expired-fit") << endl;
        cancelled++;
        retry();
    }
    else if (due > now())
        schedule(CHECK_CLOCK, due);
    else {
        Frame data = request;
        data.type = DATA;
        service({TRANSMIT, data});
    }
}

void RMac::closeReservation()
{
    receivingBurst = false;
    if (reservation->received) {
        Frame ack = reservation->request;
        ack.type = ACK_DATA;
        ack.destination = ack.source;
        ack.bitmap = reservation->received;
        neighbors.at(ack.source).lastAck = ack;
        acknowledge(ack);
    }
    else
        emptySlots++;
    reservation.reset();
}

void RMac::acknowledge(const Frame& f)
{
    if (auto slot = controlSlot(f.destination))
        schedule(ACKNOWLEDGE, *slot, f);
}

void RMac::applyAck(uint32_t bitmap)
{
    for (int i = int(burst.size()) - 1; i >= 0; --i) {
        if (bitmap & (1u << i)) {
            burst.erase(burst.begin() + i);
            confirmed++;
        }
    }
    // A partial bitmap creates a new burst containing only missing frames.
    request.attempt = 0;
    state = IDLE;
}

void RMac::retry()
{
    state = IDLE;
    retryAt = std::max(retryAt, now() + (1 + intrand(2)) * period);
    if (request.attempt > unsigned(retries)) {
        PacketDropDetails drop;
        drop.setReason(RETRY_LIMIT_REACHED);
        for (const auto& packet : burst) {
            emit(packetDroppedSignal, packet.get(), &drop);
            failed++;
        }
        burst.clear();
        request.attempt = 0;
    }
}

void RMac::handleUpperPacket(Packet *packet)
{
    std::unique_ptr<Packet> owner(packet);
    auto mac = packet->findTag<MacAddressReq>();
    auto protocol = packet->findTag<PacketProtocolTag>();
    if (!mac || !protocol || protocol->getProtocol() != (native ? &oceanProtocol : &Protocol::ipv4) || packet->hasBitError() ||
        packet->getDataLength() > B(mtu) || packet->getDataLength().get<b>() % 8 ||
        !neighbors.count(mac->getDestAddress()) || !neighbors.at(mac->getDestAddress()).firstListen) {
        PacketDropDetails drop;
        drop.setReason(OTHER_PACKET_DROP);
        emit(packetDroppedSignal, packet, &drop);
        failed++;
        return;
    }
    request.destination = mac->getDestAddress();
    burst.push_back(std::move(owner));
}

queueing::IPassivePacketSource *RMac::getProvider(const cGate *gate)
{
    return gate->getId() == upperLayerInGateId ? txQueue.get() : nullptr;
}

void RMac::handlePullPacketProcessed(Packet *, const cGate *, bool)
{
    throw cRuntimeError("R-MAC requires whole packets");
}

void RMac::stop()
{
    running = listening = transmitting = receivingBurst = false;
    cancelEvent(timer);
    events.clear();
    discoveries.clear();
    neighbors.clear();
    requests.clear();
    reservation.reset();
    burst.clear();
    exclusions.clear();
    request.attempt = 0;
    retryAt = 0;
    state = IDLE;
}

void RMac::handleStartOperation(LifecycleOperation *operation)
{
    MacProtocolBase::handleStartOperation(operation);
    // On initial start the base class calls this before initialize() has
    // obtained the radio timing. Defer slot validation and random offsets
    // until then. Subsequent lifecycle starts already have the frame times.
    if (controlTime > 0)
        beginSetup();
}

void RMac::handleStopOperation(LifecycleOperation *operation)
{
    stop();
    MacProtocolBase::handleStopOperation(operation);
}

void RMac::handleCrashOperation(LifecycleOperation *operation)
{
    stop();
    MacProtocolBase::handleCrashOperation(operation);
}

void RMac::finish()
{
    int schedules = 0;
    for (const auto& entry : neighbors)
        schedules += entry.second.firstListen != 0;
    if (native || refresh) {
        recordScalar("refreshes", refreshes);
        recordScalar("cancelled", cancelled);
        recordScalar("overheard", overheard);
    }
    recordScalar("schedules", schedules);
    recordScalar("sleeps", sleeps);
    recordScalar("grants", grants);
    recordScalar("notifications", notifications);
    recordScalar("excluded", excluded);
    recordScalar("dataSent", dataSent);
    recordScalar("delivered", delivered);
    recordScalar("confirmed", confirmed);
    recordScalar("failed", failed);
    recordScalar("pending", burst.size());
    recordScalar("timeouts", timeouts);
    recordScalar("emptySlots", emptySlots);
    recordScalar("repeats", repeats);
    recordScalar("busyWindows", busyWindows);
}

} // namespace inet
