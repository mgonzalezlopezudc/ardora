// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <sstream>
#include "inet/common/Simsignals.h"
#include "ardora/applications/maritime/OceanControl.h"
#include "ardora/applications/maritime/MarineObservationGateway.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

class OceanManager : public UdpBasicApp
{
  protected:
    std::vector<ocean::Control> requests;
    int refusals = 0;
    int notifications = 0;
    bool ignored = false;

    virtual void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            if (cStringTokenizer(par("destAddresses").stringValue()).asVector().size() != 1 ||
                localPort <= 0 || localPort > 65535 || destPort <= 0 || destPort > 65535 ||
                SimTime(par("sendInterval").doubleValue()) <= SIMTIME_ZERO)
                throw cRuntimeError("Expected one managed station, valid ports and a positive command interval");
            std::istringstream input(par("commands").stringValue());
            int64_t op, id, value;
            while (input >> std::ws && !input.eof()) {
                if (!(input >> op >> id >> value) || id <= 0 || id > UINT32_MAX || value < 0 ||
                    value > UINT32_MAX || op < 1 || op > 255)
                    throw cRuntimeError("Invalid ocean command triple");
                requests.push_back({static_cast<ocean::Operation>(op), static_cast<uint32_t>(id), static_cast<uint32_t>(value)});
            }
            if (requests.empty())
                throw cRuntimeError("Missing ocean command");
        }
    }

    virtual void processSend() override
    {
        if (static_cast<size_t>(numSent + 1) < requests.size())
            UdpBasicApp::processSend();
        else {
            // Leave the socket open for replies without polling an empty script.
            sendPacket();
            if (stopTime >= CLOCKTIME_ZERO) {
                selfMsg->setKind(STOP);
                scheduleClockEventAt(stopTime, selfMsg);
            }
        }
    }

    virtual void sendPacket() override
    {
        if (static_cast<size_t>(numSent) < requests.size()) {
            auto packet = requests[numSent].packet();
            emit(packetSentSignal, packet);
            socket.sendTo(packet, chooseDestAddr(), destPort);
            numSent++;
        }
    }

    virtual void processPacket(Packet *packet) override
    {
        auto reply = ocean::Control::read(packet);
        if (reply.id && packet->getTag<L4PortInd>()->getSrcPort() == destPort &&
            packet->getTag<L3AddressInd>()->getSrcAddress() == destAddresses.at(0) &&
            std::any_of(requests.begin(), requests.begin() + numSent,
                        [&](const auto& command) { return command.matches(reply); })) {
            if (!ignored && reply.id == par("loseReply").intValue()) {
                ignored = true;
                delete packet;
                return;
            }
            emit(registerSignal("replyOperation"), static_cast<intval_t>(reply.op));
            emit(registerSignal("transaction"), static_cast<intval_t>(reply.id));
            emit(registerSignal("intervalMs"), static_cast<intval_t>(reply.value));
            if (reply.op == ocean::REFUSED)
                refusals++;
            if (reply.op == ocean::NOTIFY)
                notifications++;
        }
        UdpBasicApp::processPacket(packet);
    }

    virtual void finish() override
    {
        recordScalar("refusals", refusals);
        recordScalar("notifications", notifications);
        recordScalar("managementTxBytes", numSent * ocean::Control::SIZE);
        UdpBasicApp::finish();
    }
};

Define_Module(OceanManager);

class OceanLossGateway : public MarineObservationGateway
{
  protected:
    int dropped = 0;

    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override
    {
        simtime_t created;
        auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), created);
        if (header && header->getSourceId() == par("dropSource").intValue() && created == SimTime(par("dropAcquisition").doubleValue())) {
            dropped++;
            delete packet;
            return;
        }
        MarineObservationGateway::socketDataArrived(socket, packet);
    }

    virtual void finish() override
    {
        recordScalar("injectedLoss", dropped);
        MarineObservationGateway::finish();
    }
};

Define_Module(OceanLossGateway);

} // namespace inet
