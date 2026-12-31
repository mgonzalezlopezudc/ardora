// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSAPPLICATION_H
#define __INET_JANUSAPPLICATION_H

#include <map>
#include <set>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "ardora/linklayer/janus/JanusHeader_m.h"
#include "ardora/linklayer/janus/JanusAnnexD.h"
#include "inet/queueing/common/PassivePacketSinkRef.h"
#include "inet/queueing/contract/IActivePacketSource.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet::janus {

/**
 * @ingroup maritime_janus
 *
 * Generates and consumes logical baseline JANUS messages through the local MAC.
 */
class INET_API JanusApplication : public SimpleModule, public queueing::IActivePacketSource
{
  protected:
    queueing::PassivePacketSinkRef consumer;
    cMessage *sendTimer = nullptr;
    Ptr<const JanusHeader> baselineHeader;
    Ptr<const JanusHeader> repeatAnnouncement;
    simtime_t sendInterval;
    bool annexEnabled = false;
    bool annexSender = false;
    std::set<std::pair<int, int>> salsaNeighbours;
    int salsaPendingMasks = 0;
    uint32_t salsaOccupied = 0;
    int salsaPhy = -1;
    int salsaNetwork = -1;
    bool salsaSelectionsAgree = true;
    cMessage *salsaResponseTimer = nullptr;
    JanusAnnexMessage salsaResponse;
    uint32_t salsaResponseOccupied = 0;
    bool salsaResponseBusy = false;
    bool annexPending = false;
    uint8_t requestCrc = 0;
    JanusAnnexMessage outgoing;
    std::vector<std::string> annexChatMessages;
    size_t annexChatNext = 0;
    std::vector<int> annexChatPending;
    struct ChatReceiveWindow { int next; std::set<int> received; };
    std::map<std::pair<int, int>, ChatReceiveWindow> annexChatWindows;
    bool environmentalStation = false;
    bool environmentalRequester = false;
    physicallayer::IRadio *environmentalBandC = nullptr;
    physicallayer::IRadio *environmentalBandE = nullptr;
    std::vector<uint8_t> v3RawCargo;
    bool v3RawCargoEnabled = false;
    bool chatSender = false;
    bool reliableChat = false;
    bool reliableDelivered = false;
    int reliableAttempts = 0;
    std::string reliablePrefix;
    bool awaitingResponse = false;
    int annexEnvironmentalFlags = 0;
    simtime_t chatBaselineDuration;
    bool experimentSender = false;
    bool experimentSink = false;
    std::map<uint16_t, simtime_t> reservations; // Exclusive receiver deadlines by experiment transaction ID.
    static simsignal_t v3RawCargoReceivedSignal;
    static simsignal_t baselineReceivedSignal;
    static simsignal_t experimentAnnouncementSignal;
    static simsignal_t experimentDeliverySignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    void initializeAnnex();
    void initializeEnvironmentalModems();
    void selectEnvironmentalModem(const Packet& packet);
    void sendEnvironmentalResponse(int flags);
    void consumeEnvironmentalResponse(const std::string& text, int expectedFlags);
    void submitAnnex(JanusAnnexMessage message, bool original = false);
    void receiveAnnex(const Packet& packet);
    void submitSalsaResponse();
    void enqueueBaseline(const Ptr<const JanusHeader>& header, bool followUp = false);
    void enqueueV3RawCargo();
    void enqueueChat(const std::string& text);
    void submitReliableChat();
    void receiveReliableChat(int sender, const std::string& text);
    void enqueueChatTo(int destination, const std::string& text);
    void receiveChat(const Packet& packet);
    void enqueueExperimentFrame(int type, uint64_t data);
    void receiveExperimentFrame(const Packet& packet);

  public:
    virtual ~JanusApplication();
    virtual queueing::IPassivePacketSink *getConsumer(const cGate *gate) override;
    virtual void handleCanPushPacketChanged(const cGate *gate) override;
    virtual void handlePushPacketProcessed(Packet *packet, const cGate *gate, bool successful) override;
};

} // namespace inet::janus

#endif
