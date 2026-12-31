// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/janus/JanusApplication.h"

#include "ardora/applications/janus/JanusAisContact.h"
#include "ardora/applications/janus/JanusEnvironmentalRequest.h"

#include <algorithm>
#include <charconv>
#include <sstream>
#include "ardora/linklayer/janus/JanusEmergencyReq_m.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"
#include "inet/common/ProtocolTag_m.h"

namespace inet::janus {

namespace {

int64_t number(const std::string& token, int base)
{
    int64_t value = 0;
    const auto end = token.data() + token.size();
    auto result = std::from_chars(token.data(), end, value, base);
    if (result.ec != std::errc() || result.ptr != end)
        throw cRuntimeError("Invalid JANUS field value '%s'", token.c_str());
    return value;
}

std::map<std::string, int64_t> parseFields(const char *text)
{
    std::map<std::string, int64_t> fields;
    std::istringstream input(text);
    std::string token;
    while (input >> token) {
        auto sep = token.find('=');
        if (!sep || sep == std::string::npos || !fields.emplace(token.substr(0, sep), number(token.substr(sep + 1), 10)).second)
            throw cRuntimeError("Invalid or duplicate JANUS field '%s'", token.c_str());
    }
    return fields;
}

int firstBit(uint32_t mask)
{
    for (int i = 0; i < 32; ++i)
        if (mask & (1u << i))
            return i;
    return -1;
}

} // namespace

void JanusApplication::initializeAnnex()
{
    const std::string role = par("annexRole").stdstringValue();
    if (role == "off")
        return;
    annexEnabled = true;
    annexSender = role == "sender";
    const simtime_t responseDelay = par("salsaResponseDelay");
    if (responseDelay < SIMTIME_ZERO)
        throw cRuntimeError("SALSA response delay must be nonnegative");
    salsaResponseTimer = new cMessage("SALSA response");
    auto mac = getModuleByPath("^.mac");
    if ((!annexSender && role != "peer") || experimentSender || experimentSink || environmentalStation ||
            environmentalRequester || chatSender || reliableChat || par("announceSingleRepeat").boolValue() ||
            !mac || !mac->hasPar("enableAnnexD") || !mac->par("enableAnnexD").boolValue())
        throw cRuntimeError("JANUS Annex D requires a dedicated endpoint and enableAnnexD");
    auto radio = getModuleByPath("^.radio");
    chatBaselineDuration = janusChipDuration(Hz(radio->par("bandwidth")), baselineChips) *
            checkedChipMultiplier(radio->par("chipMultiplier"));
    const int chatStart = par("annexChatStartId");
    if (chatStart < 0 || chatStart > 31)
        throw cRuntimeError("Invalid JANUS cumulative chat start ID");
    if (!annexSender)
        return;
    outgoing.user = par("classUserId");
    outgoing.type = par("applicationType");
    if (outgoing.user == 12 && outgoing.type == 0 &&
            (par("salsaExpectedNeighbours").intValue() < 1 || par("salsaExpectedNeighbours").intValue() > 2048))
        throw cRuntimeError("SALSA expected neighbour count must be between 1 and 2048");
    outgoing.fields = parseFields(par("annexFields"));
    outgoing.text = par("chatText").stdstringValue();
    const auto texts = par("annexChatMessages").stdstringValue();
    if (!texts.empty()) {
        if (outgoing.user != 11 || (outgoing.type != 3 && outgoing.type != 4) ||
                outgoing.fields["ack"] || outgoing.fields["ackInfo"] != 1 ||
                outgoing.fields["id"] < 0 || outgoing.fields["id"] > 31 ||
                par("chatDestinationId").intValue() == 255 || !outgoing.text.empty() ||
                !par("annexOpaqueHex").stdstringValue().empty())
            throw cRuntimeError("Invalid JANUS acknowledged chat sequence configuration");
        std::istringstream input(texts);
        std::string text;
        while (std::getline(input, text, '|')) {
            if (text.empty())
                throw cRuntimeError("Empty JANUS chat sequence message");
            annexChatMessages.push_back(text);
        }
        if (texts.back() == '|' || annexChatMessages.size() > 32)
            throw cRuntimeError("Invalid JANUS chat sequence length");
    }
    const auto hex = par("annexOpaqueHex").stdstringValue();
    if (hex.size() % 2 || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        throw cRuntimeError("Invalid JANUS externally encoded octets");
    for (size_t i = 0; i < hex.size(); i += 2)
        outgoing.opaque.push_back(number(hex.substr(i, 2), 16));
    const auto reservation = par("annexReservation").intValue();
    if (reservation < -1 || reservation > 127)
        throw cRuntimeError("Invalid JANUS reservation index");
    outgoing.reservationIndex = reservation;
    if (outgoing.user == 11 || (outgoing.user == 0 && outgoing.type <= 3)) {
        outgoing.fields["sender"] = par("chatStationId").intValue();
        outgoing.fields["destination"] = par("chatDestinationId").intValue();
    }
}

void JanusApplication::submitAnnex(JanusAnnexMessage message, bool original)
{
    message.receive = !getModuleByPath("^.mac")->par("transmitOnly").boolValue();
    message.forward = par("annexForwarding");
    message.mobile = par("mobilityFlag");
    auto packet = encodeAnnexD(message, chatBaselineDuration);
    if (original) {
        requestCrc = packet->peekAtFront<JanusHeader>()->getCrc();
        annexPending = true;
        if (message.user == 8 && message.type == 50) {
            auto request = JanusEnvironmentalRequest::decode(*packet);
            annexEnvironmentalFlags = request && request->supported() ? request->flags : 0;
        }
    }
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (message.user == 0)
        packet->addTag<JanusEmergencyReq>();
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
}

void JanusApplication::submitSalsaResponse()
{
    submitAnnex(salsaResponse);
    if (salsaResponseBusy) {
        JanusAnnexMessage mask;
        mask.user = 12;
        mask.type = 2;
        mask.fields = {{"occupied", salsaResponseOccupied}};
        submitAnnex(mask);
    }
}

void JanusApplication::receiveAnnex(const Packet& packet)
{
    auto decoded = decodeAnnexD(packet, chatBaselineDuration);
    if (!decoded)
        return;
    auto& message = *decoded;
    auto& f = message.fields;
    const int station = par("chatStationId");
    if (f.count("destination") && f.at("destination") != 255 && f.at("destination") != station)
        return;
    emit(registerSignal("annexReceived"), &packet);
    std::ostringstream fields;
    for (const auto& entry : f)
        fields << entry.first << "=" << entry.second << " ";
    emit(registerSignal("annexFieldsReceived"), fields.str().c_str());
    const bool respond = !annexSender && par("annexRespond").boolValue();
    const int crc = packet.peekAtFront<JanusHeader>(b(64))->getCrc();
    JanusAnnexMessage reply;
    reply.user = message.user;
    auto& r = reply.fields;
    if (message.user == 11 && message.opaque.empty()) {
        if (!message.text.empty()) {
            emit(registerSignal("chatReceived"), message.text.c_str());
            if (message.type == 2 && annexPending && annexEnvironmentalFlags &&
                    (par("chatDestinationId").intValue() == 255 || f.at("sender") == par("chatDestinationId").intValue()))
                consumeEnvironmentalResponse(message.text, annexEnvironmentalFlags);
        }
        if (message.type < 3)
            return;
        if (f.at("ack")) {
            if (!annexChatMessages.empty() && outgoing.user == 11 && message.type == outgoing.type &&
                    f.at("destination") == station && f.at("sender") == outgoing.fields.at("destination")) {
                const int targetId = f.at("id");
                const int targetIndex = (targetId - int(outgoing.fields["id"]) + 32) % 32;
                if (size_t(targetIndex) < annexChatNext) {
                    const bool success = f.at("coding") == 0;
                    // A cumulative ACK can name an ID already individually
                    // acknowledged after an earlier packet was lost.
                    auto end = std::remove_if(annexChatPending.begin(), annexChatPending.end(), [&](int id) {
                        const int index = (id - int(outgoing.fields["id"]) + 32) % 32;
                        return success && f.at("ackInfo") ? index <= targetIndex : id == targetId;
                    });
                    const auto count = annexChatPending.end() - end;
                    annexChatPending.erase(end, annexChatPending.end());
                    for (int i = 0; i < count; ++i)
                        emit(registerSignal("annexAcknowledged"), success ? 1L : 0L);
                }
            }
            else if (annexPending && outgoing.user == 11 && message.type == outgoing.type &&
                    !outgoing.fields["ack"] && outgoing.fields["ackInfo"] &&
                    f.at("destination") == station && f.at("sender") == outgoing.fields.at("destination") &&
                    f.at("id") == outgoing.fields["id"]) {
                annexPending = false;
                emit(registerSignal("annexAcknowledged"), f.at("coding") ? 0L : 1L);
            }
        }
        else if (respond && f.at("ackInfo") && f.at("destination") == station) {
            reply.type = message.type;
            r = {{"sender", station}, {"destination", f.at("sender")}, {"id", f.at("id")}, {"ack", 1}};
            if (par("annexCumulativeAck").boolValue()) {
                auto key = std::make_pair(int(f.at("sender")), message.type);
                auto it = annexChatWindows.emplace(key, ChatReceiveWindow{int(par("annexChatStartId")), {}}).first;
                auto& window = it->second;
                window.received.insert(f.at("id"));
                if (f.at("id") == window.next) {
                    int last = window.next;
                    while (window.received.erase(window.next)) {
                        last = window.next;
                        window.next = (window.next + 1) % 32;
                    }
                    r["id"] = last;
                    r["ackInfo"] = 1;
                }
            }
            submitAnnex(reply);
        }
    }
    else if (message.user == 2) {
        for (int i = 1; i <= 1 + f.at("extra"); ++i) {
            if (auto report = janusPositionReport(message, i)) {
                Packet position("Underwater AIS position", report);
                emit(registerSignal("underwaterAisPosition"), &position);
            }
        }
    }
    else if (message.user == 8) {
        selectEnvironmentalModem(packet);
        emit(registerSignal("requestedPhyReceived"), static_cast<intval_t>(f.at("phy")));
        emit(registerSignal("environmentalSelection"), static_cast<intval_t>(packet.peekAtFront<JanusHeader>()->getApplicationData() >> 24));
        auto request = JanusEnvironmentalRequest::decode(packet);
        if (request) {
            if (!request->supported())
                emit(registerSignal("unsupportedSelection"), static_cast<intval_t>(request->flags));
            if (respond && request->supported() && par("environmentalResponseEnabled").boolValue())
                sendEnvironmentalResponse(request->flags);
        }
    }
    else if (message.user == 0 && message.type == 6 && respond) {
        reply.type = 7;
        r = parseFields(par("annexReplyFields"));
        r["requestCrc"] = crc;
        submitAnnex(reply);
    }
    else if (message.user == 12 && respond && message.type == 0) {
        auto local = parseFields(par("annexReplyFields"));
        const int phy = firstBit(f.at("phyMask") & local["phyMask"] & 0x7fff);
        const int net = firstBit(f.at("netMask") & local["netMask"] & 0xff);
        if (phy < 0 || net < 0)
            return;
        const auto address = local["dynamic"];
        if (address < 0 || address >= 32)
            throw cRuntimeError("Invalid SALSA dynamic address");
        if (local["occupied"] < 0 || local["occupied"] > UINT32_MAX)
            throw cRuntimeError("Invalid SALSA address mask");
        const auto occupied = local["occupied"] | (1LL << address);
        const bool busy = occupied & (1LL << f.at("dynamic"));
        reply.type = 1;
        r = {{"fixed", local["fixed"]}, {"dynamic", address}, {"requestCrc", crc},
             {"phy", phy}, {"network", net}, {"busy", busy}};
        if (salsaResponseTimer->isScheduled())
            return;
        salsaResponse = reply;
        salsaResponseBusy = busy;
        salsaResponseOccupied = occupied;
        const simtime_t delay = par("salsaResponseDelay");
        if (delay == SIMTIME_ZERO)
            submitSalsaResponse();
        else
            scheduleAfter(delay, salsaResponseTimer);
    }
    else if (message.user == 12 && annexPending && outgoing.user == 12 && outgoing.type == 0) {
        auto& request = outgoing.fields;
        if (message.type == 1 && f.at("requestCrc") == requestCrc &&
                (request["phyMask"] & (1LL << f.at("phy"))) && (request["netMask"] & (1LL << f.at("network")))) {
            if (salsaNeighbours.size() >= size_t(par("salsaExpectedNeighbours").intValue()) ||
                    !salsaNeighbours.emplace(f.at("fixed"), f.at("dynamic")).second)
                return;
            salsaOccupied |= uint32_t(1) << f.at("dynamic");
            if (salsaPhy < 0) {
                salsaPhy = f.at("phy");
                salsaNetwork = f.at("network");
            }
            else if (salsaPhy != f.at("phy") || salsaNetwork != f.at("network"))
                salsaSelectionsAgree = false;
            if (f.at("busy"))
                ++salsaPendingMasks;
        }
        else if (message.type == 2 && salsaPendingMasks > 0) {
            // 012-02 has neither a sender nor a request reference. This
            // profile counts masks after busy responses in the current exchange.
            salsaOccupied |= uint32_t(f.at("occupied"));
            --salsaPendingMasks;
        }
        else
            return;
        if (salsaNeighbours.size() != size_t(par("salsaExpectedNeighbours").intValue()) ||
                salsaPendingMasks || !salsaSelectionsAgree)
            return;
        int address = request["dynamic"];
        if (salsaOccupied & (uint32_t(1) << address))
            address = firstBit(~salsaOccupied);
        if (address < 0)
            return;
        reply.type = 3;
        r = {{"fixed", request["fixed"]}, {"dynamic", address}, {"phy", salsaPhy}, {"network", salsaNetwork}};
        submitAnnex(reply);
        annexPending = false;
        emit(registerSignal("annexJoined"), static_cast<intval_t>(address));
    }
    else if (message.user == 12 && respond && (message.type == 50 || message.type == 52 ||
            (message.type == 53 && !f.at("snap")))) {
        reply.type = message.type == 53 ? 53 : 51;
        r = parseFields(par("annexReplyFields"));
        r["requestCrc"] = crc;
        if (reply.type == 53)
            r["snap"] = 1;
        submitAnnex(reply);
    }
}

} // namespace inet::janus
