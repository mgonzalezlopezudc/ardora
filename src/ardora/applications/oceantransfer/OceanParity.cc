// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include "ardora/applications/maritime/MarineBulkObservation.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/Simsignals.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

using namespace marinebulk;

namespace {
constexpr size_t OBJECT_SIZE = 600;
constexpr size_t BLOCKS = 4;
constexpr uint32_t XOR_VERSION = 0x02000000;

size_t blockLength(size_t index)
{
    return index == BLOCKS - 1 ? OBJECT_SIZE - (BLOCKS - 1) * SEGMENT_BYTES : SEGMENT_BYTES;
}
} // namespace

class OceanParitySender : public UdpBasicApp
{
    std::string object;
    uint64_t generation = 0;
    uint64_t created = 0;
    uint32_t checksum = 0;
    size_t index = 0;

    void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            object = par("objectPayload").stdstringValue();
            if (object.size() != OBJECT_SIZE || par("sendInterval").doubleValue() <= 0 ||
                cStringTokenizer(par("destAddresses").stringValue()).asVector().size() != 1)
                throw cRuntimeError("Parity requires one destination, positive pacing and 600 bytes");
            checksum = crc32_iso_hdlc(reinterpret_cast<const uint8_t *>(object.data()), object.size());
        }
    }

    void processStart() override
    {
        auto timestamp = MarineObservationCodec::encodeTimestamp(simTime());
        if (!timestamp || ++generation == 0)
            throw cRuntimeError("Invalid parity generation");
        created = *timestamp;
        index = 0;
        destAddresses.clear();
        destAddressStr.clear();
        UdpBasicApp::processStart();
    }

    void processSend() override
    {
        if (index == BLOCKS + size_t(par("sendParity").boolValue())) {
            processStop();
            return;
        }
        std::vector<uint8_t> bytes;
        appendUnsigned(bytes, XOR_VERSION, 4);
        appendUnsigned(bytes, generation, 8);
        appendUnsigned(bytes, OBJECT_SIZE, 4);
        appendUnsigned(bytes, index, 2);
        appendUnsigned(bytes, BLOCKS, 2);
        appendUnsigned(bytes, checksum, 4);
        if (index == BLOCKS) {
            bytes.resize(HEADER_BYTES + SEGMENT_BYTES);
            for (size_t i = 0; i < object.size(); ++i)
                bytes[HEADER_BYTES + i % SEGMENT_BYTES] ^= uint8_t(object[i]);
        }
        else {
            auto begin = object.begin() + index * SEGMENT_BYTES;
            bytes.insert(bytes.end(), begin, begin + blockLength(index));
        }
        auto header = makeShared<MarineObservationHeader>();
        header->setSourceId(42);
        header->setSequence(numSent);
        header->setCreationTimeNs(created);
        header->setPayloadLength(bytes.size());
        auto packet = new Packet("coded block", header);
        packet->insertAtBack(makeShared<BytesChunk>(std::move(bytes)));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, destAddresses.at(0), destPort);
        ++numSent;
        ++index;
        clocktime_t delay = par("sendInterval");
        if (stopTime >= CLOCKTIME_ZERO && getClockTime() + delay >= stopTime) {
            selfMsg->setKind(STOP);
            scheduleClockEventAt(stopTime, selfMsg);
        }
        else
            scheduleClockEventAfter(delay, selfMsg);
    }
};

Define_Module(OceanParitySender);

class OceanParityReceiver : public UdpBasicApp
{
    simtime_t age;
    uint64_t generation = 0, created = 0;
    uint32_t checksum = 0;
    std::array<std::vector<uint8_t>, BLOCKS + 1> blocks;
    int delivered = 0, recovered = 0, failures = 0;
    bool closed = false;

    void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            age = par("maximumAge");
            if (age <= SIMTIME_ZERO)
                throw cRuntimeError("Parity requires a positive maximumAge");
        }
    }

    void processPacket(Packet *packet) override
    {
        std::unique_ptr<Packet> owned(packet);
        simtime_t time;
        auto header = MarineObservationCodec::readHeader(*packet, HEADER_BYTES + SEGMENT_BYTES, simTime(), time);
        if (!header || header->getSourceId() != 42 || simTime() - time >= age ||
            header->getPayloadLength() <= HEADER_BYTES || packet->getTag<L4PortInd>()->getSrcPort() != destPort)
            return;
        auto wire = MarineObservationCodec::readBytes(*packet);
        if (!wire)
            return;
        const auto& bytes = wire->getBytes();
        constexpr auto base = MarineObservationCodec::HEADER_BYTES;
        auto index = readUnsigned(bytes, base + 16, 2);
        auto id = readUnsigned(bytes, base + 4, 8);
        auto crc = readUnsigned(bytes, base + 20, 4);
        if (id == 0 || id < generation || index > BLOCKS || readUnsigned(bytes, base, 4) != XOR_VERSION ||
            readUnsigned(bytes, base + 12, 4) != OBJECT_SIZE || readUnsigned(bytes, base + 18, 2) != BLOCKS ||
            bytes.size() != base + HEADER_BYTES + blockLength(index))
            return;
        if (id > generation) {
            generation = id;
            created = header->getCreationTimeNs();
            checksum = crc;
            closed = false;
            blocks = {};
        }
        if (created != header->getCreationTimeNs() || checksum != crc)
            return;
        emit(registerSignal("blockReceived"), static_cast<intval_t>(index));
        emit(packetReceivedSignal, packet);
        ++numReceived;
        if (closed || !blocks[index].empty())
            return;
        blocks[index].assign(bytes.begin() + base + HEADER_BYTES, bytes.end());
        auto missing = std::find(blocks.begin(), blocks.end(), std::vector<uint8_t>{});
        if (missing == blocks.end() || std::any_of(missing + 1, blocks.end(), [](const auto& b) { return b.empty(); }))
            return;
        // A missing parity block means all four original blocks have arrived.
        bool repair = missing != blocks.begin() + BLOCKS;
        if (repair) {
            *missing = blocks[BLOCKS];
            for (auto it = blocks.begin(); it != blocks.begin() + BLOCKS; ++it)
                if (it != missing)
                    for (size_t i = 0; i < it->size(); ++i)
                        (*missing)[i] ^= (*it)[i];
            missing->resize(blockLength(missing - blocks.begin()));
        }
        closed = true;
        std::vector<uint8_t> data;
        for (size_t i = 0; i < BLOCKS; ++i)
            data.insert(data.end(), blocks[i].begin(), blocks[i].end());
        if (crc32_iso_hdlc(data) != checksum) {
            ++failures;
            return;
        }
        ++delivered;
        recovered += repair;
        auto signal = registerSignal("deliveredOctet");
        for (auto octet : data)
            emit(signal, static_cast<intval_t>(octet));
    }

    void finish() override
    {
        UdpBasicApp::finish();
        recordScalar("delivered", delivered);
        recordScalar("recovered", recovered);
        recordScalar("checksumFailures", failures);
    }
};

Define_Module(OceanParityReceiver);

} // namespace inet
