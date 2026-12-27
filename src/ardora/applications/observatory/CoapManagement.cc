// SPDX-License-Identifier: LGPL-3.0-or-later
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>
#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
#include "ardora/applications/maritime/OceanControl.h"

namespace inet {
class CoapManagement : public UdpBasicApp
{
    bool client = false, pending = false;
    int sequence = 0;
    ocean::Control command;
    L3Address requester;
    int requesterPort = 0;
    std::vector<uint8_t> header;

    void transmit(const std::vector<uint8_t>& bytes, const L3Address& address, int port) {
        auto packet = new Packet("coap", makeShared<BytesChunk>(bytes));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, address, port);
        numSent++;
    }
    virtual void initialize(int stage) override {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            client = par("role").stdstringValue() == "client";
    }
    virtual void sendPacket() override {
        if (!client || sequence >= 4)
            return;
        // GET status, PUT interval-ms=2000, PUT status=1, GET status. Distinct message IDs and tokens.
        sequence++;
        pending = true;
        std::vector<uint8_t> bytes{0x42, static_cast<uint8_t>(sequence == 2 || sequence == 3 ? 3 : 1), 0,
                                   static_cast<uint8_t>(sequence), 0xa0, static_cast<uint8_t>(sequence)};
        std::string path = sequence == 2 ? "interval-ms" : "status";
        bytes.push_back(0xb0 + path.size());
        bytes.insert(bytes.end(), path.begin(), path.end());
        if (sequence == 2)
            bytes.insert(bytes.end(), {0x10, 0xff, '2', '0', '0', '0'});
        else if (sequence == 3)
            bytes.insert(bytes.end(), {0x10, 0xff, '1'});
        transmit(bytes, chooseDestAddr(), destPort);
    }
    virtual void processPacket(Packet *packet) override {
        auto source = packet->getTag<L3AddressInd>()->getSrcAddress();
        auto port = packet->getTag<L4PortInd>()->getSrcPort();
        if (!packet->hasBitError() && client && source == destAddresses.at(0) && port == destPort) {
            auto bytes = packet->peekDataAsBytes()->getBytes();
            if (bytes.size() >= 7 && bytes[0] == 0x62 && bytes[2] == 0 && pending && bytes[3] == sequence &&
                bytes[4] == 0xa0 && bytes[5] == bytes[3] && bytes[6] == 0xff &&
                std::all_of(bytes.begin() + 7, bytes.end(), [](unsigned char c) { return std::isdigit(c); })) {
                auto value = std::string(bytes.begin() + 7, bytes.end());
                if (!value.empty() && value.size() <= 7) {
                    pending = false;
                    emit(registerSignal("responseId"), static_cast<intval_t>(sequence));
                    emit(registerSignal("responseCode"), static_cast<intval_t>(bytes[1]));
                    emit(registerSignal("responseValue"), static_cast<intval_t>(std::stol(value)));
                }
            }
        }
        else if (!packet->hasBitError() && !client && source == destAddresses.at(0) && port == par("sensorPort").intValue()) {
            auto reply = ocean::Control::read(packet);
            if (pending && command.matches(reply)) {
                std::vector<uint8_t> bytes = header;
                bytes[0] = 0x60 | (header[0] & 15); // ACK, same token and message ID
                if (par("swapReadIds").boolValue() && command.op == ocean::READ && bytes.size() == 6 &&
                    bytes[2] == 0 && (bytes[3] == 1 || bytes[3] == 4) && bytes[4] == 0xa0 && bytes[5] == bytes[3])
                    bytes[3] = bytes[5] = 5 - bytes[3]; // Fault injection for the scripted GET pair.
                bytes[1] = reply.op == ocean::STATUS ? 69 : reply.op == ocean::ACCEPTED ? 68 : 133;
                bytes.push_back(0xff);
                auto value = std::to_string(reply.value);
                bytes.insert(bytes.end(), value.begin(), value.end());
                transmit(bytes, requester, requesterPort);
                pending = false;
            }
        }
        else if (!packet->hasBitError() && !client && !pending) {
            auto bytes = packet->peekDataAsBytes()->getBytes();
            if (bytes.size() >= 5 && (bytes[0] & 0xf0) == 0x40 && (bytes[0] & 15) <= 8) {
                size_t start = 4 + (bytes[0] & 15);
                if (start < bytes.size()) {
                    auto option = bytes[start];
                    size_t length = option & 15;
                    if ((option >> 4) == 11 && length < 13 && start + 1 + length <= bytes.size()) {
                        std::string path(bytes.begin() + start + 1, bytes.begin() + start + 1 + length);
                        size_t end = start + 1 + length;
                        uint32_t value = 0;
                        ocean::Operation op = ocean::REFUSED;
                        if (bytes[1] == 1 && path == "status" && end == bytes.size())
                            op = ocean::READ;
                        else if (bytes[1] == 3 && (path == "interval-ms" || path == "status") && end + 2 < bytes.size() &&
                                 bytes[end] == 0x10 && bytes[end+1] == 0xff) {
                            std::string digits(bytes.begin() + end + 2, bytes.end());
                            if (digits.size() <= 7 && std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isdigit(c); })) {
                                value = std::stoul(digits);
                                if (value >= 1 && value <= 3600000)
                                    op = path == "status" ? ocean::WRITE_STATUS : ocean::WRITE;
                            }
                        }
                        if (op != ocean::REFUSED) {
                            command = {op, static_cast<uint32_t>(++sequence), value};
                            requester = source;
                            requesterPort = port;
                            header.assign(bytes.begin(), bytes.begin() + start);
                            pending = true;
                            socket.sendTo(command.packet(), destAddresses.at(0), par("sensorPort"));
                        }
                    }
                }
            }
        }
        UdpBasicApp::processPacket(packet);
    }
};
Define_Module(CoapManagement);
}
