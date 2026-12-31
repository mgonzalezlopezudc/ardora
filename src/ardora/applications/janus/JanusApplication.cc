// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/janus/JanusApplication.h"

#include <cmath>
#include <iomanip>
#include <sstream>

#include "ardora/applications/janus/JanusEnvironmentalRequest.h"
#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/janus/JanusExperiment.h"
#include "ardora/linklayer/janus/JanusHeaderSerializer.h"
#include "ardora/linklayer/janus/JanusIntervals.h"
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"
#include "ardora/physicallayer/wireless/janus/JanusTransmitter.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::janus {

Define_Module(JanusApplication);

simsignal_t JanusApplication::v3RawCargoReceivedSignal = registerSignal("v3RawCargoReceived");
simsignal_t JanusApplication::baselineReceivedSignal = registerSignal("baselineReceived");
simsignal_t JanusApplication::experimentAnnouncementSignal = registerSignal("experimentAnnouncement");
simsignal_t JanusApplication::experimentDeliverySignal = registerSignal("experimentDelivery");

JanusApplication::~JanusApplication()
{
    cancelAndDelete(sendTimer);
    cancelAndDelete(salsaResponseTimer);
}

void JanusApplication::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        consumer.reference(gate("out"), true);
        const auto classUserId = par("classUserId").intValue();
        const auto applicationType = par("applicationType").intValue();
        const auto applicationData = par("applicationData").intValue();
        experimentSender = par("experimentRole").stdstringValue() == "sender";
        experimentSink = par("experimentRole").stdstringValue() == "sink";
        const auto cargo = par("experimentCargo").intValue();
        if ((experimentSender || experimentSink) && par("announceSingleRepeat").boolValue())
            throw cRuntimeError("A JANUS experiment endpoint cannot use single-repeat service");
        if ((experimentSender && applicationData > UINT16_MAX) || cargo < -1 || cargo > UINT16_MAX ||
            (!experimentSender && cargo != -1))
            throw cRuntimeError("JANUS experiment requires a 16-bit transaction ID and optional 16-bit sender cargo");
        if (classUserId < 0 || classUserId > 255 || applicationType < 0 || applicationType > 63 ||
            applicationData < 0 || uint64_t(applicationData) >= (1ULL << 34))
            throw cRuntimeError("JANUS application parameters do not fit their baseline fields");
        const auto packetVersion = par("packetVersion").intValue();
        if (packetVersion != 3 && packetVersion != janusPacketVersion)
            throw cRuntimeError("JANUS packetVersion must be 3 or 4");
        if (packetVersion == 3 && (par("announceSingleRepeat").boolValue() || experimentSender || experimentSink ||
                par("annexRole").stdstringValue() != "off" || par("environmentalRole").stdstringValue() != "off" ||
                par("reliableChat").boolValue()))
            throw cRuntimeError("JANUS version 3 supports baseline, raw cargo and generic chat services only");
        const auto rawHex = par("v3RawCargoHex").stdstringValue();
        int rawLengthIndex = -1;
        if (!rawHex.empty()) {
            if (packetVersion != 3 || par("sendChat").boolValue() || rawHex.size() % 2 != 0 || rawHex.size() > 960)
                throw cRuntimeError("JANUS raw cargo requires version 3, even-length hex and a dedicated sender");
            auto nibble = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            for (size_t i = 0; i < rawHex.size(); i += 2) {
                int high = nibble(rawHex[i]), low = nibble(rawHex[i + 1]);
                if (high < 0 || low < 0)
                    throw cRuntimeError("JANUS raw cargo must contain only hexadecimal digits");
                v3RawCargo.push_back((high << 4) | low);
            }
            const size_t size = v3RawCargo.size();
            rawLengthIndex = size == 1 ? 1 : size == 2 ? 2 : size == 4 ? 3 :
                    size >= 8 && size <= 480 && size % 8 == 0 ? 3 + size / 8 : -1;
            if (rawLengthIndex < 0)
                throw cRuntimeError("Unsupported JANUS v3 raw cargo length: %zu bytes", size);
            auto mac = getModuleByPath("^.mac");
            if (!mac || !mac->hasPar("enableV3RawCargo") || !mac->par("enableV3RawCargo").boolValue() ||
                    !mac->hasPar("transmitLegacy") || !mac->par("transmitLegacy").boolValue())
                throw cRuntimeError("JANUS raw cargo requires enableV3RawCargo and transmitLegacy in the MAC");
        }
        auto header = makeShared<JanusHeader>();
        header->setVersion(packetVersion);
        header->setClassUserId(classUserId);
        header->setApplicationType(applicationType);
        header->setApplicationData(applicationData);
        if (!v3RawCargo.empty()) {
            header->setClassUserId(16);
            header->setApplicationType(0);
            header->setApplicationData((uint64_t(applicationData) & ~63ULL) | rawLengthIndex);
        }
        auto role = par("environmentalRole").stdstringValue();
        environmentalStation = role == "station";
        environmentalRequester = role == "requester";
        chatSender = par("sendChat").boolValue();
        bool responseEnabled = par("environmentalResponseEnabled").boolValue();
        auto stationId = par("chatStationId").intValue();
        auto destinationId = par("chatDestinationId").intValue();
        if (stationId < 0 || stationId > 254 || destinationId < 0 || destinationId > 255)
            throw cRuntimeError("JANUS chat station or destination ID is out of range");
        if ((chatSender && (role != "off" || experimentSender || experimentSink || par("announceSingleRepeat").boolValue())) ||
                (responseEnabled && !environmentalStation && par("annexRole").stdstringValue() != "peer"))
            throw cRuntimeError("JANUS chat sender and environmental response roles are incompatible");
        reliableChat = par("reliableChat");
        if (reliableChat) {
            const auto source = par("reliableSource").intValue();
            const auto destination = par("reliableDestination").intValue();
            const auto relay = par("reliableRelay").intValue();
            const auto id = par("reliableId").intValue();
            const auto retries = par("reliableRetries").intValue();
            if (source < 0 || source > 254 || destination < 0 || destination > 254 || source == destination ||
                    relay < -1 || relay > 254 || relay == source || relay == destination ||
                    (stationId != source && stationId != destination && stationId != relay) ||
                    id < 0 || id > UINT16_MAX || retries < 0 || retries >= INT_MAX ||
                    simtime_t(par("reliableTimeout")) <= SIMTIME_ZERO)
                throw cRuntimeError("Invalid JANUS reliable chat route, transaction or retry settings");
            if (chatSender || experimentSender || experimentSink || role != "off" || par("announceSingleRepeat").boolValue())
                throw cRuntimeError("JANUS reliable chat requires dedicated endpoints");
            reliablePrefix = "ARDORA-R1 " + std::to_string(source) + " " + std::to_string(destination) + " " +
                    std::to_string(id) + " ";
            if (stationId == source && par("chatText").stdstringValue().empty())
                throw cRuntimeError("JANUS reliable chat requires nonempty text");
        }
        auto mac = getModuleByPath("^.mac");
        v3RawCargoEnabled = mac && mac->hasPar("enableV3RawCargo") && mac->par("enableV3RawCargo").boolValue();
        if (mac && mac->hasPar("enableChatCargo") && mac->par("enableChatCargo").boolValue()) {
            auto radio = getModuleByPath("^.radio");
            chatBaselineDuration = janusChipDuration(Hz(radio->par("bandwidth")), baselineChips);
            if (radio->hasPar("chipMultiplier"))
                chatBaselineDuration *= checkedChipMultiplier(radio->par("chipMultiplier"));
        }
        else if (chatSender || responseEnabled || reliableChat)
            throw cRuntimeError("JANUS chat transmission requires enableChatCargo in the MAC");
        if (responseEnabled && (!std::isfinite(par("bathyDepth").doubleValue()) || par("bathyDepth").doubleValue() < 0 ||
                !std::isfinite(par("bathyTemperature").doubleValue()) || !std::isfinite(par("veloDepth").doubleValue()) ||
                par("veloDepth").doubleValue() < 0 || !std::isfinite(par("veloSpeed").doubleValue()) || par("veloSpeed").doubleValue() <= 0))
            throw cRuntimeError("Invalid JANUS environmental measurements");
        if (role != "off") {
            auto radio = getModuleByPath("^.radio");
            if ((!environmentalStation && role != "requester") || experimentSender || experimentSink ||
                    par("announceSingleRepeat") || !radio || Hz(radio->par("bandwidth")) != Hz(4160) ||
                    Hz(radio->par("centerFrequency")) != Hz(11520))
                throw cRuntimeError("JANUS 008-50 requires a dedicated requester or station in Band A");
            if (!environmentalStation) {
                int flags = (par("requestBathy") ? JanusEnvironmentalRequest::BATHY : 0) |
                        (par("requestVelo") ? JanusEnvironmentalRequest::VELO : 0);
                JanusEnvironmentalRequest request{flags, par("requestedPhy").intValue(), par("soundVelocityCode").intValue(),
                        par("requestTimeCode").intValue(), par("channelModelCode").intValue()};
                header->setClassUserId(8);
                header->setApplicationType(50);
                header->setApplicationData(request.encode());
            }
        }
        initializeAnnex();
        initializeEnvironmentalModems();
        if (mac && mac->hasPar("transmitOnly") && mac->par("transmitOnly"))
            header->setTxRxFlag(false);
        header->setMobilityFlag(par("mobilityFlag").boolValue());
        header->setCrc(computeJanusCrc(*header));
        header->markImmutable();
        baselineHeader = header;

        if (par("announceSingleRepeat").boolValue()) {
            if (uint64_t(applicationData) >= (1ULL << 26))
                throw cRuntimeError("A JANUS single-repeat observation must fit in 26 application-data bits");
            const auto index = par("repeatIntervalIndex").intValue();
            const auto count = par("repeatCount").intValue();
            if (index < 0 || index > 127 || count < 1 || count > INT_MAX)
                throw cRuntimeError("JANUS repeat index must be 0..127 and repeatCount must be positive");
            auto announcement = makeShared<JanusHeader>(*header);
            announcement->setScheduleFlag(true);
            announcement->setApplicationData(((0x80ULL | uint64_t(index)) << 26) | uint64_t(applicationData));
            announcement->setCrc(computeJanusCrc(*announcement));
            announcement->markImmutable();
            repeatAnnouncement = announcement;
        }

        sendInterval = par("sendInterval");
        if (sendInterval <= SIMTIME_ZERO)
            throw cRuntimeError("JANUS sendInterval must be positive");
        sendTimer = new cMessage("Generate JANUS baseline message");
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        simtime_t startTime = par("startTime");
        if (startTime < SIMTIME_ZERO)
            throw cRuntimeError("JANUS startTime must be nonnegative");
        if (reliableChat)
            sendTimer->setSchedulingPriority(1); // Accept an ACK delivered on the deadline tick.
        if ((!annexEnabled || annexSender) && !experimentSink && !environmentalStation &&
                (!reliableChat || par("chatStationId").intValue() == par("reliableSource").intValue()))
            scheduleAt(startTime, sendTimer);
    }
}

void JanusApplication::handleMessage(cMessage *message)
{
    if (message == sendTimer) {
        if (annexSender) {
            if (annexChatMessages.empty())
                submitAnnex(outgoing, true);
            else {
                auto message = outgoing;
                message.text = annexChatMessages[annexChatNext];
                message.fields["id"] = (outgoing.fields["id"] + annexChatNext) % 32;
                annexChatPending.push_back(message.fields["id"]);
                submitAnnex(message);
                if (++annexChatNext < annexChatMessages.size())
                    scheduleAfter(sendInterval, sendTimer);
            }
        }
        else if (reliableChat)
            submitReliableChat();
        else if (experimentSender) {
            const auto id = baselineHeader->getApplicationData();
            if (par("sendWakeMarker").boolValue())
                enqueueExperimentFrame(experiment::wake, id);
            enqueueExperimentFrame(experiment::announcement, experiment::reservation | id);
            const auto cargo = par("experimentCargo").intValue();
            if (cargo >= 0)
                enqueueExperimentFrame(experiment::cargo, id << 16 | uint64_t(cargo));
        }
        else if (!v3RawCargo.empty()) {
            enqueueV3RawCargo();
            scheduleAfter(sendInterval, sendTimer);
        }
        else if (chatSender) {
            enqueueChat(par("chatText").stdstringValue());
            scheduleAfter(sendInterval, sendTimer);
        }
        else if (repeatAnnouncement != nullptr) {
            enqueueBaseline(repeatAnnouncement);
            for (int i = 1; i < par("repeatCount").intValue(); i++)
                enqueueBaseline(repeatAnnouncement, true);
            enqueueBaseline(baselineHeader, true);
        }
        else {
            enqueueBaseline(baselineHeader);
            awaitingResponse = environmentalRequester;
            scheduleAfter(sendInterval, sendTimer);
        }
    }
    else if (message == salsaResponseTimer)
        submitSalsaResponse();
    else {
        auto packet = check_and_cast<Packet *>(message);
        emit(baselineReceivedSignal, packet);
        if (v3RawCargoEnabled && !packet->hasBitError() && packet->getDataLength() > B(8) &&
                packet->getDataLength() == B(packet->getDataLength().get<B>())) {
            const auto bytes = packet->peekDataAsBytes()->getBytes();
            const int size = janusV3CargoSize(bytes);
            // Bit 2 of the first byte is the schedule flag; raw cargo is unscheduled.
            if (size > 0 && !(bytes[0] & 0x04) && bytes.size() == size_t(8 + size))
                emit(v3RawCargoReceivedSignal, packet);
        }
        if (experimentSink)
            receiveExperimentFrame(*packet);
        if (annexEnabled)
            receiveAnnex(*packet);
        else
            receiveChat(*packet);
        if (environmentalStation) {
            if (auto request = JanusEnvironmentalRequest::decode(*packet)) {
                selectEnvironmentalModem(*packet);
                emit(request->supported() ? registerSignal("environmentalSelection") : registerSignal("unsupportedSelection"),
                        static_cast<intval_t>(request->flags));
                if (request->supported() && par("environmentalResponseEnabled").boolValue()) {
                    sendEnvironmentalResponse(request->flags);
                }
            }
        }
        delete packet;
    }
}

void JanusApplication::initializeEnvironmentalModems()
{
    if (!par("environmentalModemEnabled").boolValue())
        return;
    if (!environmentalStation && !(annexEnabled && !annexSender))
        throw cRuntimeError("Environmental modem selection requires a station or Annex D peer");
    auto resolve = [this](const char *parameter, double center, double width) -> physicallayer::IRadio * {
        const char *path = par(parameter).stringValue();
        if (!*path)
            return nullptr;
        auto module = getModuleByPath(path);
        auto radio = dynamic_cast<physicallayer::IRadio *>(module);
        if (!radio || module == getModuleByPath("^.radio") || !module->hasPar("centerFrequency") ||
                !module->hasPar("bandwidth") || !module->hasPar("initialRadioMode") || !module->hasPar("switchingTimes") ||
                !dynamic_cast<physicallayer::JanusTransmitter *>(module->getSubmodule("transmitter")) ||
                Hz(module->par("centerFrequency")) != Hz(center) || Hz(module->par("bandwidth")) != Hz(width) ||
                module->par("initialRadioMode").stdstringValue() != "off")
            throw cRuntimeError("%s must name a dedicated, initially off JANUS radio in the specified band", parameter);
        // A second request can arrive immediately after the first. INET radios
        // reject a new mode command while a timed switch is still in progress.
        std::istringstream times(module->par("switchingTimes").stdstringValue());
        std::string unit;
        times >> unit;
        for (int i = 0; i < 25; ++i) {
            double delay;
            if (!(times >> delay) || delay != 0)
                throw cRuntimeError("%s requires immediate radio mode switches", parameter);
        }
        return radio;
    };
    environmentalBandC = resolve("environmentalBandCRadio", 9700, 2600);
    environmentalBandE = resolve("environmentalBandERadio", 28000, 6500);
    if (!environmentalBandC && !environmentalBandE)
        throw cRuntimeError("Environmental modem selection requires at least one secondary radio");
}

void JanusApplication::selectEnvironmentalModem(const Packet& packet)
{
    if (!par("environmentalModemEnabled").boolValue())
        return;
    auto request = JanusEnvironmentalRequest::decode(packet);
    if (!request || !request->supported())
        return;
    auto selected = request->phy == 12 ? environmentalBandC : request->phy == 13 ? environmentalBandE : nullptr;
    if (!selected) {
        emit(registerSignal("environmentalModemSelection"), -1L);
        return;
    }
    auto previous = selected == environmentalBandC ? environmentalBandE : environmentalBandC;
    if (previous)
        previous->setRadioMode(physicallayer::IRadio::RADIO_MODE_OFF);
    selected->setRadioMode(physicallayer::IRadio::RADIO_MODE_RECEIVER);
    emit(registerSignal("environmentalModemSelection"), static_cast<intval_t>(request->phy));
}

void JanusApplication::enqueueV3RawCargo()
{
    auto packet = std::make_unique<Packet>("JANUS v3 raw cargo", baselineHeader);
    packet->insertAtBack(makeShared<BytesChunk>(v3RawCargo));
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
}

void JanusApplication::enqueueChat(const std::string& text)
{
    enqueueChatTo(par("chatDestinationId").intValue(), text);
}

void JanusApplication::submitReliableChat()
{
    if (reliableAttempts > par("reliableRetries").intValue()) {
        emit(registerSignal("reliableResult"), 0L);
        return;
    }
    const int relay = par("reliableRelay");
    enqueueChatTo(relay < 0 ? par("reliableDestination").intValue() : relay,
            reliablePrefix + "D " + par("chatText").stdstringValue());
    ++reliableAttempts;
    emit(registerSignal("reliableAttempt"), static_cast<intval_t>(reliableAttempts));
    scheduleAfter(par("reliableTimeout"), sendTimer);
}

void JanusApplication::receiveReliableChat(int sender, const std::string& text)
{
    if (text.compare(0, reliablePrefix.size(), reliablePrefix) != 0)
        return;
    const int station = par("chatStationId");
    const int source = par("reliableSource");
    const int destination = par("reliableDestination");
    const int relay = par("reliableRelay");
    const auto body = text.substr(reliablePrefix.size());
    const bool data = body.size() > 2 && body.compare(0, 2, "D ") == 0;
    if (station == relay) {
        // Only forward one hop in the direction selected by the envelope.
        if (sender == source && data)
            enqueueChatTo(destination, text);
        else if (sender == destination && body == "A")
            enqueueChatTo(source, text);
    }
    else if (station == destination && sender == (relay < 0 ? source : relay) && data) {
        if (!reliableDelivered) {
            reliableDelivered = true;
            emit(registerSignal("chatReceived"), body.c_str() + 2);
        }
        // Repeat the acknowledgement if the previous one was lost.
        enqueueChatTo(sender, reliablePrefix + "A");
    }
    else if (station == source && sender == (relay < 0 ? destination : relay) &&
            body == "A" && reliableAttempts && sendTimer->isScheduled()) {
        cancelEvent(sendTimer);
        emit(registerSignal("reliableResult"), 1L);
    }
}

void JanusApplication::enqueueChatTo(int destination, const std::string& text)
{
    auto packet = makeJanusChat(text, par("chatStationId").intValue(), destination,
        par("mobilityFlag").boolValue(), chatBaselineDuration, par("packetVersion").intValue());
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
}

void JanusApplication::receiveChat(const Packet& packet)
{
    if (chatBaselineDuration == SIMTIME_ZERO || packet.getDataLength() <= B(8))
        return;
    auto header = validateJanusChat(packet, chatBaselineDuration, true);
    if (!header || packet.hasBitError())
        return;
    auto data = header->getApplicationData();
    int destination = (data >> 3) & 255;
    if (destination != 255 && destination != par("chatStationId").intValue())
        return;
    auto bytes = packet.peekDataAsBytes()->getBytes();
    std::string text;
    bool padding = false;
    for (size_t i = 8; i + 2 < bytes.size(); ++i) {
        if (bytes[i] == 0) {
            padding = true;
            continue;
        }
        if (padding || bytes[i] > 127)
            return;
        text.push_back(char(bytes[i]));
    }
    if (reliableChat) {
        if (destination != 255)
            receiveReliableChat((data >> 11) & 255, text);
        return;
    }
    emit(registerSignal("chatReceived"), text.c_str());
    if (environmentalRequester && awaitingResponse)
        consumeEnvironmentalResponse(text, int(baselineHeader->getApplicationData() >> 24));
}

void JanusApplication::sendEnvironmentalResponse(int flags)
{
    std::ostringstream text;
    text << std::setprecision(17) << "ARDORA-ENV1 " << flags;
    if (flags & JanusEnvironmentalRequest::BATHY)
        text << " " << par("bathyDepth").doubleValue() << " " << par("bathyTemperature").doubleValue();
    if (flags & JanusEnvironmentalRequest::VELO)
        text << " " << par("veloDepth").doubleValue() << " " << par("veloSpeed").doubleValue();
    enqueueChat(text.str());
}

void JanusApplication::consumeEnvironmentalResponse(const std::string& text, int expectedFlags)
{
    std::istringstream input(text);
    std::string magic;
    int flags;
    double bd = 0, bt = 0, vd = 0, vs = 0;
    if (!(input >> magic >> flags) || magic != "ARDORA-ENV1" ||
            flags != expectedFlags || flags == 0 || (flags & ~9) ||
            ((flags & 8) && (!(input >> bd >> bt) || !std::isfinite(bd) || bd < 0 || !std::isfinite(bt))) ||
            ((flags & 1) && (!(input >> vd >> vs) || !std::isfinite(vd) || vd < 0 || !std::isfinite(vs) || vs <= 0)))
        return;
    input >> std::ws;
    if (!input.eof())
        return;
    awaitingResponse = false;
    if (annexEnabled && annexSender)
        annexPending = false;
    if (flags & 8) {
        emit(registerSignal("bathyDepthReceived"), bd);
        emit(registerSignal("bathyTemperatureReceived"), bt);
    }
    if (flags & 1) {
        emit(registerSignal("veloDepthReceived"), vd);
        emit(registerSignal("veloSpeedReceived"), vs);
    }
    emit(registerSignal("environmentalResponse"), static_cast<intval_t>(flags));
}

void JanusApplication::enqueueExperimentFrame(int type, uint64_t data)
{
    auto header = makeShared<JanusHeader>(*baselineHeader);
    header->setClassUserId(experiment::userClass);
    header->setApplicationType(type);
    header->setApplicationData(data);
    header->setScheduleFlag(type == experiment::announcement);
    header->setCrc(computeJanusCrc(*header));
    header->markImmutable();
    enqueueBaseline(header);
}

void JanusApplication::receiveExperimentFrame(const Packet& packet)
{
    const auto header = decodeJanusHeader(packet);
    if (!header || header->getClassUserId() != experiment::userClass)
        return;
    const uint64_t data = header->getApplicationData();
    if (header->getApplicationType() == experiment::announcement && header->getScheduleFlag() &&
        (data >> 16) == (experiment::reservation >> 16)) {
        // The zero-delay MAC-to-app connection delivers the announcement at
        // receive completion, the same origin used by JanusMac::recordOccupancy.
        const uint16_t id = data & UINT16_MAX;
        const auto schedule = decodeJanusSchedule(*header);
        if (!schedule || schedule->interval > SimTime::getMaxTime() - simTime())
            return;
        reservations[id] = simTime() + schedule->interval;
        emit(experimentAnnouncementSignal, static_cast<intval_t>(id));
    }
    else if (header->getApplicationType() == experiment::cargo && !header->getScheduleFlag() && data <= UINT32_MAX) {
        auto it = reservations.find(data >> 16);
        if (it != reservations.end()) {
            if (simTime() < it->second)
                emit(experimentDeliverySignal, static_cast<intval_t>(data & UINT16_MAX));
            reservations.erase(it);
        }
    }
}

void JanusApplication::enqueueBaseline(const Ptr<const JanusHeader>& header, bool followUp)
{
    auto packet = std::make_unique<Packet>("JANUS baseline", header);
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (repeatAnnouncement != nullptr) {
        auto request = packet->addTag<JanusScheduleReq>();
        request->setAnnouncementId(1);
        request->setFollowUp(followUp);
    }
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
}

queueing::IPassivePacketSink *JanusApplication::getConsumer(const cGate *gate)
{
    return gate == this->gate("out") ? consumer.getNullable() : nullptr;
}

void JanusApplication::handleCanPushPacketChanged(const cGate *)
{
}

void JanusApplication::handlePushPacketProcessed(Packet *, const cGate *, bool)
{
}

} // namespace inet::janus
