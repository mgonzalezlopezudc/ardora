// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cstdio>
#include <set>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

namespace {

std::string checksum(const std::string& body)
{
    unsigned value = 0;
    for (unsigned char ch : body)
        value ^= ch;
    char result[4];
    std::snprintf(result, sizeof(result), "*%02X", value);
    return result;
}

// One source in the exercise. Terminate the five-character header with NUL.
const std::string source = "s:AI0001";
const std::string prefix = std::string("UdPbC", 6) + "\\" + source + checksum(source) + "\\";

bool validDatagram(const std::string& data)
{
    auto start = prefix.size();
    if (data.size() < start + 12 || data.compare(0, start, prefix) || data.compare(start, 7, "!AIVDM,"))
        return false;
    auto body = data.substr(start + 1, data.size() - start - 6);
    return data.substr(data.size() - 5) == checksum(body) + "\r\n";
}

} // namespace

class BridgeNmeaApp : public ApplicationBase, public cListener, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    L3Address group;
    int port = 0;
    int recorderId = -1;
    simsignal_t sentence;
    std::set<Packet *> pending;
    int sent = 0;
    int received = 0;
    int displayed = 0;
    int rejected = 0;
    int ageSamples = 0;
    int socketErrors = 0;
    simtime_t ageSum;

    void clear()
    {
        if (recorderId >= 0) {
            if (auto recorder = getSimulation()->getModule(recorderId))
                recorder->unsubscribe(sentence, this);
            recorderId = -1;
        }
        for (auto packet : pending)
            cancelAndDelete(packet);
        pending.clear();
    }

  protected:
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            group = L3Address(par("group").stringValue());
            auto number = par("port").intValue();
            if (!group.isMulticast() || number < 1 || number > UINT16_MAX || par("displayDelay").doubleValue() < 0)
                throw cRuntimeError("Expected multicast group, valid UDP port and nonnegative displayDelay");
            port = number;
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            sentence = registerSignal("sentenceEncoded");
        }
    }

    void handleStartOperation(LifecycleOperation *) override
    {
        socket.bind(port);
        if (*par("recorderModule").stringValue()) {
            socket.setMulticastLoop(false);
            socket.setTimeToLive(1);
            auto recorder = getModuleByPath(par("recorderModule"));
            if (!recorder)
                throw cRuntimeError("AIS recorder not found");
            recorder->subscribe(sentence, this);
            recorderId = recorder->getId();
        }
        else
            socket.joinMulticastGroup(group);
    }

    void handleStopOperation(LifecycleOperation *) override { clear(); socket.close(); }
    void handleCrashOperation(LifecycleOperation *) override { clear(); socket.destroy(); }

    void receiveSignal(cComponent *, simsignal_t, const char *value, cObject *) override
    {
        Enter_Method_Silent();
        std::string data = prefix + value;
        auto payload = makeShared<BytesChunk>(std::vector<uint8_t>(data.begin(), data.end()));
        // Instrumentation only. No time field is added to the wire format.
        payload->addTag<CreationTimeTag>()->setCreationTime(simTime());
        socket.sendTo(new Packet("Bridge VDM", payload), group, port);
        sent++;
    }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg->isSelfMessage()) {
            auto packet = check_and_cast<Packet *>(msg);
            pending.erase(packet);
            // The recorder adds local instrumentation. A wire-only peer has
            // no such tag, but its checksummed sentence is still usable.
            if (auto tag = packet->peekData()->findTag<CreationTimeTag>()) {
                ageSum += simTime() - tag->getCreationTime();
                ageSamples++;
            }
            displayed++;
            delete packet;
        }
        else
            socket.processMessage(msg);
    }

    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        received++;
        auto payload = packet->peekDataAsBytes();
        auto& bytes = payload->getBytes();
        if (!validDatagram(std::string(bytes.begin(), bytes.end()))) {
            rejected++;
            delete packet;
            return;
        }
        pending.insert(packet);
        scheduleAfter(par("displayDelay"), packet);
    }

    void socketErrorArrived(UdpSocket *, Indication *indication) override { ++socketErrors; delete indication; }
    void socketClosed(UdpSocket *) override {}

    using cListener::finish;
    void finish() override
    {
        recordScalar("sentencesSent", sent);
        recordScalar("sentencesReceived", received);
        recordScalar("sentencesRejected", rejected);
        recordScalar("sentencesDisplayed", displayed);
        recordScalar("socketErrors", socketErrors);
        recordScalar("displayAgeSamples", ageSamples);
        if (ageSamples)
            recordScalar("meanDisplayAgeSeconds", ageSum.dbl() / ageSamples);
        ApplicationBase::finish();
    }

  public:
    ~BridgeNmeaApp() override { clear(); }
};

Define_Module(BridgeNmeaApp);

} // namespace inet
