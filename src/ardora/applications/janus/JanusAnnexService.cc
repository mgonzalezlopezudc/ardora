// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/janus/JanusApplication.h"

#include "ardora/applications/janus/JanusAisContact.h"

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
    auto mac = getModuleByPath("^.mac");
    if ((!annexSender && role != "peer") || experimentSender || experimentSink || environmentalStation ||
            environmentalRequester || chatSender || reliableChat || par("announceSingleRepeat").boolValue() ||
            !mac || !mac->hasPar("enableAnnexD") || !mac->par("enableAnnexD").boolValue())
        throw cRuntimeError("JANUS Annex D requires a dedicated endpoint and enableAnnexD");
    auto radio = getModuleByPath("^.radio");
    chatBaselineDuration = janusChipDuration(Hz(radio->par("bandwidth")), baselineChips) *
            checkedChipMultiplier(radio->par("chipMultiplier"));
    if (!annexSender)
        return;
    outgoing.user = par("classUserId");
    outgoing.type = par("applicationType");
    outgoing.fields = parseFields(par("annexFields"));
    outgoing.text = par("chatText").stdstringValue();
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
    }
    packet->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
    if (message.user == 0)
        packet->addTag<JanusEmergencyReq>();
    if (!consumer.canPushPacket(packet.get()))
        throw cRuntimeError("JANUS application requires an accepting packet queue");
    consumer.pushPacket(packet.release());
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
        if (!message.text.empty())
            emit(registerSignal("chatReceived"), message.text.c_str());
        if (message.type < 3)
            return;
        if (f.at("ack")) {
            if (annexPending && outgoing.user == 11 && message.type == outgoing.type &&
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
        emit(registerSignal("requestedPhyReceived"), static_cast<intval_t>(f.at("phy")));
        emit(registerSignal("environmentalSelection"), static_cast<intval_t>(packet.peekAtFront<JanusHeader>()->getApplicationData() >> 24));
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
        submitAnnex(reply);
        if (busy) {
            reply.type = 2;
            r = {{"occupied", occupied}};
            submitAnnex(reply);
        }
    }
    else if (message.user == 12 && annexPending && outgoing.user == 12 && outgoing.type == 0) {
        // One responding neighbour in this profile. A busy response must be
        // followed by its used-address mask before choosing a replacement.
        auto& request = outgoing.fields;
        int address = request["dynamic"];
        if (message.type == 1 && !awaitingNeighbourMask && f.at("requestCrc") == requestCrc &&
                (request["phyMask"] & (1LL << f.at("phy"))) && (request["netMask"] & (1LL << f.at("network")))) {
            request["phy"] = f.at("phy");
            request["network"] = f.at("network");
            awaitingNeighbourMask = f.at("busy");
            if (awaitingNeighbourMask)
                return;
        }
        else if (message.type == 2 && awaitingNeighbourMask) {
            address = firstBit(~uint32_t(f.at("occupied")));
            if (address < 0)
                return;
        }
        else
            return;
        reply.type = 3;
        r = {{"fixed", request["fixed"]}, {"dynamic", address}, {"phy", request.at("phy")}, {"network", request.at("network")}};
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
