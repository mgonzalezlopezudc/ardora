// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"

namespace inet {

void OceanPeer::handleStartOperation(LifecycleOperation *)
{
    auto table = check_and_cast<IInterfaceTable *>(getModuleByPath("^.interfaceTable"));
    auto nic = table->findInterfaceByName("wlan0");
    if (!nic || nic->getMtu() < 68 || par("nodeId").intValue() < 1 || par("nodeId").intValue() > 255)
        throw cRuntimeError("OceanPeer requires wlan0 with MTU >= 68 B and nodeId in 1..255");
    interfaceId = nic->getInterfaceId();
    id = par("nodeId");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(5980);
    socket.setBroadcast(true);
    socket.setTimeToLive(1);
    // Single-trial profiles never replay a past acquisition after a restart.
    if (!started) {
        active = started = true;
        start();
    }
}

void OceanPeer::clear()
{
    active = false;
    for (auto& entry : timers)
        cancelAndDelete(entry.second);
    timers.clear();
}

void OceanPeer::handleStopOperation(LifecycleOperation *)
{
    clear();
    socket.close();
    delayActiveOperationFinish(SimTime(1));
}

void OceanPeer::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void OceanPeer::handleCrashOperation(LifecycleOperation *operation)
{
    clear();
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void OceanPeer::at(int kind, simtime_t when)
{
    auto& timer = timers[kind];
    if (!timer) {
        timer = new cMessage("ocean timer", kind);
        // Complete same-time UDP reception before deciding to transmit or time out.
        timer->setSchedulingPriority(10);
    }
    rescheduleAt(when, timer);
}

void OceanPeer::cancel(int kind)
{
    auto it = timers.find(kind);
    if (it != timers.end())
        cancelEvent(it->second);
}

void OceanPeer::handleMessageWhenUp(cMessage *message)
{
    if (message->isSelfMessage())
        tick(message->getKind());
    else
        socket.processMessage(message);
}

void OceanPeer::transmit(Type type, uint8_t destination, uint64_t a, uint64_t b, uint64_t c)
{
    std::vector<uint8_t> bytes{1, type, id, destination};
    for (auto value : {a, b, c})
        for (int shift = 56; shift >= 0; shift -= 8)
            bytes.push_back(static_cast<uint8_t>(value >> shift));
    auto packet = new Packet("ocean");
    packet->insertAtBack(makeShared<BytesChunk>(bytes));
    packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
    socket.sendTo(packet, Ipv4Address::ALLONES_ADDRESS, 5980);
    sent++;
    EV_INFO << "OCEAN tx " << simTime() << " " << int(id) << " " << int(type) << " " << int(destination)
            << " " << a << " " << b << " " << c << endl;
}

bool OceanPeer::isValid(const Frame& f)
{
    if (f.destination == f.source)
        return false;
    switch (f.type) {
        case MU_REF:
            return !f.destination && f.a && !f.c;
        case MU_REPLY:
            return f.destination && f.a && f.b <= f.c;
        case MU_FIT:
            return f.destination && (f.a >> 32) && f.b >= 990000000000ULL && f.b <= 1010000000000ULL;
        case BEACON:
            return f.source == 1 && !f.destination && f.a >= 1 && f.a <= 4 && !f.c;
        case QUERY:
            return f.destination == 1 && f.a >= 1 && f.a <= 3 && !f.c;
        case RESPONSE:
            return f.source == 1 && f.destination && f.a >= 1 && f.a <= 3 && !f.c;
        case SLOT:
            return f.destination == 1 && f.a == f.source && !f.b && !f.c;
        case PULSE:
            return !f.destination && !f.a && !f.b && !f.c;
        case REPORT:
            return f.destination == 1 && f.c >= 2 && f.c <= 2000000001 && ((f.c & 1) || !f.b);
        case HELLO:
        case ESCAPE:
            return !f.destination && !f.b && !f.c;
        case PATH:
            return f.destination && f.a && f.a <= 255 && f.a != f.destination && f.a != f.source && !f.c;
        case SAMPLE:
            return f.destination && f.a && f.a <= 255 && f.b <= 2 && f.c <= 255 &&
                   (!f.c || (f.a == f.source && f.b == 2 && f.c != f.destination && f.c != f.source));
        case RTS:
        case CTS:
        case WARNING:
        case DATA:
            return f.destination && (f.a == 1 || f.a == 2) && !f.b && !f.c;
    }
    return false;
}

void OceanPeer::socketDataArrived(UdpSocket *, Packet *packet)
{
    std::unique_ptr<Packet> owner(packet);
    if (!active)
        return;
    if (packet->getDataLength() != B(28)) {
        malformed++;
        return;
    }
    auto bytes = packet->peekDataAsBytes()->getBytes();
    if (bytes[0] != 1 || bytes[1] < BEACON || bytes[1] > MU_FIT || !bytes[2] || bytes[2] == id) {
        malformed++;
        return;
    }
    auto read = [&](int pos) {
        uint64_t result = 0;
        for (int i = 0; i < 8; ++i)
            result = (result << 8) | bytes[pos + i];
        return result;
    };
    Frame frame{static_cast<Type>(bytes[1]), bytes[2], bytes[3], read(4), read(12), read(20)};
    if (!isValid(frame)) {
        malformed++;
        return;
    }
    received++;
    EV_INFO << "OCEAN rx " << simTime() << " " << int(id) << " " << int(frame.type) << " "
            << int(frame.source) << " " << int(frame.destination) << " " << frame.a << " " << frame.b << " " << frame.c << endl;
    accept(frame);
}

void OceanPeer::finish()
{
    recordScalar("submitted", sent);
    recordScalar("received", received);
    recordScalar("malformed", malformed);
    ApplicationBase::finish();
}

} // namespace inet
