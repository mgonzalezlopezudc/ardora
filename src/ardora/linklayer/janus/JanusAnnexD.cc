// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/linklayer/janus/JanusAnnexD.h"

#include <algorithm>
#include <cmath>
#include <set>
#include "ardora/linklayer/janus/JanusIntervals.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::janus {

int janusChatLength(int exponent, int count)
{
    if (exponent < 0 || exponent > 3 || count < 0 || count > 31)
        throw cRuntimeError("Invalid JANUS cargo granularity or length code");
    constexpr int bases[] = {0, 32, 96, 224};
    return bases[exponent] + ((count + 1) << exponent);
}

// Table XXIX specifies the polynomial. This profile uses a zero initial
// register, MSB first, with the high byte transmitted first.
uint16_t janusCargoCrc(const uint8_t *data, size_t length)
{
    uint16_t crc = 0;
    for (size_t i = 0; i < length; ++i) {
        crc ^= uint16_t(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x8005 : 0);
    }
    return crc;
}

int janusAisDepthCode(double metres)
{
    if (!std::isfinite(metres) || metres < 0 || metres > 11400)
        return 1023;
    if (metres < 700)
        return int(metres);
    if (metres < 1000)
        return 700 + int((metres - 700) / 10);
    if (metres < 3000)
        return 730 + int((metres - 1000) / 20);
    if (metres < 6000)
        return 830 + int((metres - 3000) / 25);
    return 950 + int((metres - 6000) / 75);
}

int janusAisSpeedCode(double knots)
{
    if (!std::isfinite(knots) || knots < 0)
        return 255;
    if (knots < 20)
        return int(knots * 10);
    if (knots < 70)
        return 200 + int(knots - 20);
    return knots < 86 ? 250 + int((knots - 70) / 5) : 254;
}

namespace {

void require(bool ok, const char *field)
{
    if (!ok)
        throw cRuntimeError("Invalid JANUS Annex D field or format: %s", field);
}

// Reject incomplete sequences, overlong encodings, surrogates and
// code points outside the Unicode range in SMS UTF-8 mode.
bool validUtf8(const std::string& text)
{
    size_t i = 0;
    while (i < text.size()) {
        unsigned char first = text[i++];
        if (first < 128)
            continue;
        if (first < 0xc2 || first > 0xf4)
            return false;
        int n = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        unsigned code = first & (0x3f >> n);
        for (int j = 0; j < n; ++j) {
            if (i == text.size() || (text[i] & 0xc0) != 0x80)
                return false;
            code = (code << 6) | (text[i++] & 63);
        }
        if ((n == 2 && code < 0x800) || (n == 3 && code < 0x10000) ||
                (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff)
            return false;
    }
    return true;
}

// Each table is walked in wire order for writing and reading. Only the
// application bits of the header are visited here, excluding the schedule.
struct Layout
{
    JanusAnnexMessage& message;
    bool reading;
    std::vector<bool> bits;
    size_t cursor = 0;
    std::set<std::string> used;

    int64_t value(int width, int64_t input = 0, bool signedField = false)
    {
        const int64_t limit = int64_t(1) << width;
        if (reading) {
            require(cursor + width <= bits.size(), "truncated data");
            int64_t result = 0;
            for (int i = 0; i < width; ++i)
                result = result * 2 + bits[cursor++];
            return signedField && result >= limit / 2 ? result - limit : result;
        }
        require(signedField ? input >= -limit / 2 && input < limit / 2 : input >= 0 && input < limit,
                "encoded range");
        for (int i = width - 1; i >= 0; --i)
            bits.push_back((uint64_t(input) >> i) & 1);
        return input;
    }

    int64_t field(const std::string& name, int width, bool sign = false)
    {
        used.insert(name);
        auto& code = message.fields[name];
        if (!reading) {
            const int64_t bound = int64_t(1) << (width - sign);
            require(code >= (sign ? -bound : 0) && code < bound, name.c_str());
        }
        return code = value(width, code, sign);
    }

    void zeros(int width) { require(value(width) == 0, "reserved or padding bits"); }

    void address()
    {
        require(field("sender", 8) < 255, "sender");
        field("destination", 8);
    }

    void emergency(int type)
    {
        // Tables IV–XX. The heading and XML select 08 for Trap despite
        // the conflicting type in Table XX.
        if (type <= 3) {
            zeros(1);
            address();
            const int length = type == 1 ? 14 : type == 2 ? 10 : 20;
            require(value(9, length) == length, "emergency length");
        }
        if (type == 6 || type == 7 || type == 8) {
            field("name", 4);
            if (type == 6) {
                field("request", 8);
                field("error", 2);
                field("sensor", 10);
                field("password", 10);
            }
            else {
                if (type == 7) {
                    field("error", 2);
                    field("value1", 10);
                    field("value2", 10);
                }
                else {
                    field("device", 6);
                    field("trap1", 7);
                    field("trap2", 7);
                    field("time", 2);
                }
                field("requestCrc", 8);
            }
            return;
        }
        if (type <= 3)
            country();
        if (type == 1 || type == 3) {
            field("latitude", 24, true);
            field("longitude", 25, true);
            field("depth", 13);
            field("speed", 9);
            field("heading", 9);
        }
        if (type == 1) {
            zeros(6);
            return;
        }
        field("oxygen", 6);
        field("co2", 6);
        field("co", 8);
        field("hydrogen", 6);
        if (type <= 3) {
            field("pressure", 10);
            field("temperature", 6);
            field("survivors", 8);
            zeros(4);
        }
        else if (type == 4) {
            auto month = field("month", 4);
            auto day = field("day", 5);
            auto hour = field("hour", 5);
            auto minute = field("minute", 6);
            require((!month && !day && !hour && !minute) ||
                    (month >= 1 && month <= 12 && day >= 1 && hour < 24 && minute < 60), "date or time");
            field("latitude", 24, true);
            field("longitude", 25, true);
            field("depth", 8);
            field("vehicle", 3);
        }
        else {
            country();
            field("survivors", 8);
            field("heading", 6);
            field("roll", 5, true);
            field("pitch", 5, true);
            field("temperature", 6);
            field("pressure", 9);
            field("threshold", 3);
            field("fire", 1);
            field("oxygenRemaining", 2);
            field("scrubbing", 2);
            field("primaryDamage", 3);
            field("primarySeverity", 3);
            field("secondaryDamage", 3);
            field("secondarySeverity", 3);
            field("subtype", 3);
        }
    }

    void country()
    {
        auto n = field("nationality", 10);
        require(n == 1023 || (n / 32 >= 1 && n / 32 <= 26 && n % 32 >= 1 && n % 32 <= 26), "nationality");
    }

    void ais()
    {
        field("station", 9);
        field("type1", 4);
        field("depth1", 10);
        const auto extra = field("extra", 3);
        for (int i = 1; i <= 1 + extra; ++i) {
            auto suffix = std::to_string(i);
            if (i > 1) {
                field("type" + suffix, 4);
                field("depth" + suffix, 10);
            }
            field("mmsi" + suffix, 30);
            for (std::string axis : {"latitude", "longitude"}) {
                const int width = axis == "latitude" ? 24 : 25;
                if (i == 1)
                    field(axis + suffix, width, true);
                else {
                    const auto base = message.fields.at(axis + "1");
                    const auto name = axis + suffix;
                    used.insert(name);
                    auto& coordinate = message.fields[name];
                    const auto bound = int64_t(1) << (width - 1);
                    require(reading || (coordinate >= -bound && coordinate < bound), name.c_str());
                    coordinate = base + value(16, coordinate - base, true);
                    require(coordinate >= -bound && coordinate < bound, name.c_str());
                }
            }
            field("speed" + suffix, 8);
            field("heading" + suffix, 9);
            field("status" + suffix, 4);
        }
        zeros((8 - (100 + 97 * extra) % 8) % 8);
    }

    void contact(int type)
    {
        if (type == 2) {
            field("occupied", 32);
            zeros(2);
        }
        else if (type <= 3) {
            field("fixed", 6);
            field("dynamic", 5);
            if (type == 0) {
                field("phyMask", 15);
                field("netMask", 8);
            }
            else {
                if (type == 1)
                    field("requestCrc", 8);
                require(field("phy", 4) < 15, "phy");
                field("network", 3);
                if (type == 1)
                    field("busy", 1);
                zeros(type == 1 ? 7 : 16);
            }
        }
        else if (type == 54) {
            field("requestCrc", 8);
            for (int i = 0; i < 5; ++i)
                field("char" + std::to_string(i), 5);
            field("switch", 1);
        }
        else {
            require(type >= 50 && type <= 53, "first contact type");
            field("name", 4);
            if (type == 50)
                field("neighbours", 16);
            else
                field("requestCrc", 8);
            if (type == 52) {
                field("friend1", 4);
                field("friend2", 4);
            }
            if (type == 53) {
                field("snap", 1);
                field("delay", 11);
                field("watchword", 4);
            }
            else {
                field("phy", 4);
                field("secondPhy", 4);
            }
            field("network", 3);
            field("channel", 2);
            field("gateway", 1);
            if (type == 51)
                zeros(8); // Table XXXIX takes precedence over the pseudo-XML.
        }
    }

    void chat(int type)
    {
        const bool sms = type == 1;
        const int lengthCode = sms ? 0 : value(7);
        if (sms)
            zeros(1);
        address();
        int coding = sms ? field("coding", 2) : type == 2 ? field("coding", 1) : 0;
        const bool encrypted = field("encryption", type >= 3 ? 3 : 2);
        if (sms)
            zeros(5);
        bool ack = false;
        if (!encrypted && type >= 3) {
            ack = field("ack", 1);
            field("ackInfo", 1);
            field("id", 5);
            coding = field("coding", type == 3 ? 1 : 9);
            if (ack) {
                require(coding <= 1, "ACK or NACK");
                coding = 0; // ACK text uses the default alphabet.
            }
        }
        if (encrypted || (!sms && coding > 1)) {
            // The profile owner supplies the exact bytes including any
            // metadata, padding and (for encryption) protected controls.
            if (reading) {
                while (cursor < bits.size())
                    message.opaque.push_back(value(8));
            }
            else {
                for (auto byte : message.opaque)
                    value(8, byte);
            }
            require(!message.opaque.empty(), "missing externally encoded data");
        }
        else {
            const int width = coding == 1 ? 7 : coding == 2 ? 6 : 8;
            if (reading) {
                bool ended = false;
                while (cursor + width <= bits.size()) {
                    int c = value(width);
                    if (c == 0)
                        ended = true;
                    else {
                        require(!ended && (coding != 0 || c <= 127), "text or padding");
                        message.text += char(width == 6 && c < 32 ? c + 64 : c);
                    }
                }
                zeros(bits.size() - cursor);
            }
            else {
                require(message.opaque.empty(), "unexpected encoded data");
                for (unsigned char c : message.text) {
                    require(c && (coding == 3 || c < 128), "character");
                    if (width == 6) {
                        require(c >= 32 && c <= 95 && c != 64, "six-bit character");
                        c &= 63;
                    }
                    value(width, c);
                }
            }
            require(ack || !message.text.empty(), "empty data");
            require(coding != 3 || validUtf8(message.text), "UTF-8");
        }
        if (!sms) {
            if (reading)
                require(janusChatLength(lengthCode / 32, lengthCode % 32) == int((bits.size() - 26) / 8 + 2), "chat length");
            else {
                int needed = (bits.size() - 26 + 7) / 8 + 2;
                int code = 0;
                while (code < 128 && janusChatLength(code / 32, code % 32) < needed)
                    ++code;
                require(code < 128, "chat capacity");
                const size_t size = 26 + 8 * (janusChatLength(code / 32, code % 32) - 2);
                require(message.opaque.empty() || size == bits.size(), "external payload padding");
                bits.resize(size);
                for (int i = 0; i < 7; ++i)
                    bits[i] = (code >> (6 - i)) & 1;
            }
        }
    }

    void process()
    {
        const int type = message.type;
        switch (message.user) {
            case 0:
                require(type >= 1 && type <= 8, "emergency type");
                emergency(type);
                break;
            case 2:
                require(type == 8, "underwater AIS type");
                ais();
                break;
            case 8:
                require(type == 50, "environmental type");
                field("withoutCargo", 1);
                for (auto name : {"distance","hazard","ais","wmo1","wmo2","bathy","wave","forecast","velo"})
                    field(name, 1);
                field("phy", 4);
                field("soundVelocity", 8);
                field("time", 10);
                field("channel", 2);
                break;
            case 11:
                require(type >= 1 && type <= 4, "chat type");
                chat(type);
                break;
            case 12:
                contact(type);
                break;
            case 13:
                require(type == 0, "emission control type");
                field("complete", 1);
                field("lower", 6);
                field("bandwidth", 6);
                field("reduction", 8);
                field("threshold", 3);
                field("single", 1);
                field("active", 1);
                break;
            case 17:
                require(type == 0, "Venilia type");
                field("ciphertext", 27);
                field("iv", 5);
                field("epoch", 2);
                break;
            default:
                require(false, "user class");
        }
        require(reading ? cursor == bits.size() : used.size() == message.fields.size(), "length or unrecognized field");
        require(message.user == 11 || (message.text.empty() && message.opaque.empty()), "unexpected text");
        require(message.opaque.empty() || message.text.empty(), "ambiguous payload");
    }
};

bool hasCargo(const JanusAnnexMessage& message)
{
    return message.user == 11 || message.user == 2 || (message.user == 0 && message.type <= 5);
}

int capacity(simtime_t interval, simtime_t baseline)
{
    // At rate 1/2 each octet takes 16 chips. One octet flushes the encoder.
    return int(std::min<int64_t>(interval.raw() / (baseline / 11).raw(), INT_MAX)) - 1;
}

} // namespace

std::unique_ptr<Packet> encodeAnnexD(const JanusAnnexMessage& input, simtime_t baseline)
{
    require(baseline.raw() >= 11 && input.text.size() <= 640 && input.opaque.size() <= 478, "input size or duration");
    JanusAnnexMessage message = input;
    // Version 3 with the v2 011-02 layout is a local compatibility extension.
    require(message.version == janusPacketVersion || (message.version == 3 && message.user == 11 && message.type == 2), "packet version");
    Layout layout{message, false, {}, 0, {}};
    layout.process();
    const bool cargo = hasCargo(message);
    const bool scheduled = cargo || message.user == 13;
    const bool sms = message.user == 11 && message.type == 1;
    const int width = scheduled ? 26 : 34;
    auto header = makeShared<JanusHeader>();
    header->setVersion(message.version);
    header->setClassUserId(message.user);
    header->setApplicationType(message.type);
    header->setMobilityFlag(message.mobile);
    header->setTxRxFlag(message.receive);
    header->setForwardingFlag(message.forward);
    header->setScheduleFlag(scheduled);
    uint64_t data = 0;
    for (int i = 0; i < width; ++i)
        data = (data << 1) | layout.bits.at(i);
    if (scheduled) {
        const int required = cargo ? int((layout.bits.size() - width + 7) / 8) + 2 : 0;
        int index = message.reservationIndex;
        require(index >= -1 && index < 128 && (cargo || index >= 0), "reservation");
        int available = -1;
        for (int i = index < 0 ? 0 : index; i < 128; ++i) {
            header->setApplicationData(uint64_t(i) << 26);
            auto schedule = decodeReceivedJanusSchedule(*header, true);
            if (!schedule)
                break;
            available = capacity(schedule->interval, baseline);
            if (available >= required || index >= 0) {
                index = i;
                break;
            }
        }
        require(index >= 0 && available >= required, "insufficient reservation");
        if (sms) {
            require(available <= 480 && (message.opaque.empty() || available == required), "SMS capacity");
            layout.bits.resize(width + 8 * (available - 2));
        }
        data |= uint64_t(index) << 26;
    }
    else
        require(message.reservationIndex == -1, "unexpected schedule");
    header->setApplicationData(data);
    header->setCrc(computeJanusCrc(*header));
    auto packet = std::make_unique<Packet>("JANUS Annex D", header);
    if (cargo) {
        require((layout.bits.size() - width) % 8 == 0, "octet alignment");
        std::vector<uint8_t> payload((layout.bits.size() - width) / 8);
        for (size_t i = 0; i < payload.size() * 8; ++i)
            payload[i / 8] |= layout.bits[width + i] << (7 - i % 8);
        auto crc = janusCargoCrc(payload.data(), payload.size());
        payload.push_back(crc >> 8);
        payload.push_back(crc & 255);
        packet->insertAtBack(makeShared<BytesChunk>(payload));
    }
    return packet;
}

std::optional<JanusAnnexMessage> decodeAnnexD(const Packet& packet, simtime_t baseline, bool acceptLegacy)
{
    if (packet.hasBitError() || packet.getDataLength() < B(8) || packet.getDataLength() > B(488) ||
            packet.getDataLength().get<b>() % 8 || baseline.raw() < 11)
        return {};
    try {
        auto header = packet.peekAtFront<JanusHeader>(b(64));
        if ((header->getVersion() != janusPacketVersion &&
                !(acceptLegacy && header->getVersion() == 3 && header->getClassUserId() == 11 && header->getApplicationType() == 2)) ||
                header->getCrc() != computeJanusCrc(*header))
            return {};
        JanusAnnexMessage message;
        message.version = header->getVersion();
        message.user = header->getClassUserId();
        message.type = header->getApplicationType();
        message.mobile = header->getMobilityFlag();
        message.receive = header->getTxRxFlag();
        message.forward = header->getForwardingFlag();
        const bool cargo = hasCargo(message);
        const bool scheduled = cargo || message.user == 13;
        const int size = packet.getDataLength().get<B>() - 8;
        if (header->getScheduleFlag() != scheduled || (cargo ? size < 3 : size != 0))
            return {};
        if (scheduled) {
            auto schedule = decodeReceivedJanusSchedule(*header, true);
            if (!schedule || schedule->repeat || (cargo && capacity(schedule->interval, baseline) < size))
                return {};
            if (message.user == 11 && message.type == 1 && capacity(schedule->interval, baseline) != size)
                return {};
            message.reservationIndex = schedule->index;
        }
        Layout layout{message, true, {}, 0, {}};
        for (int i = scheduled ? 25 : 33; i >= 0; --i)
            layout.bits.push_back((header->getApplicationData() >> i) & 1);
        if (cargo) {
            const auto chunk = packet.peekDataAsBytes();
            const auto& bytes = chunk->getBytes();
            const auto crc = janusCargoCrc(bytes.data() + 8, size - 2);
            if (bytes[6 + size] != (crc >> 8) || bytes[7 + size] != (crc & 255))
                return {};
            for (int i = 8; i < size + 6; ++i)
                for (int bit = 7; bit >= 0; --bit)
                    layout.bits.push_back((bytes[i] >> bit) & 1);
        }
        layout.process();
        return message;
    }
    catch (const cRuntimeError&) {
        return {};
    }
}

} // namespace inet::janus
