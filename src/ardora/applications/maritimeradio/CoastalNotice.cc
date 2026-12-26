// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritimeradio/CoastalNotice.h"

#include <algorithm>
#include <stdexcept>

namespace inet::maritimeradio {

namespace {

bool validId(const std::string& id)
{
    return id.size() == 4 && id[0] >= 'A' && id[0] <= 'Z' && id[1] >= 'A' && id[1] <= 'Z' &&
           id[2] >= '0' && id[2] <= '9' && id[3] >= '0' && id[3] <= '9';
}

bool validText(const std::string& text)
{
    return !text.empty() && text.size() <= 65535 && text.find("NNNN") == std::string::npos &&
           text.find_first_not_of(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-?:().,=/+") == std::string::npos;
}

// M.2010-3 Annex 5 Tables 27 and 28. Mode A, 10 kHz, 4-QAM, rate 1/2.
constexpr int PACKET_BYTES = 320;
constexpr int DATA_BYTES = PACKET_BYTES - 4;
constexpr int HEAD_BYTES = 16;

uint16_t crc16(const NoticeBytes& bytes, size_t count)
{
    // Annex 4 §7 specifies the polynomial. This profile starts at zero,
    // feeds the most significant bit first and applies no final XOR.
    uint16_t crc = 0;
    for (size_t i = 0; i < count; ++i) {
        crc ^= bytes[i] << 8;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}

void append16(NoticeBytes& bytes, int value)
{
    bytes.push_back(value >> 8);
    bytes.push_back(value & 255);
}

int read16(const NoticeBytes& bytes, size_t start)
{
    return (bytes[start] << 8) | bytes[start + 1];
}

// A padded data field spends two bytes on its length. A 315-byte tail
// therefore needs two packets even though 316 useful bytes fit without padding.
int countPackets(int fileBytes)
{
    return (fileBytes + DATA_BYTES - 1) / DATA_BYTES + (fileBytes % DATA_BYTES == DATA_BYTES - 1);
}

} // namespace

NoticeBytes encodeNavtex(const std::string& id, const std::string& text)
{
    if (!validId(id) || !validText(text))
        throw std::invalid_argument("Invalid NAVTEX header or unsupported text");
    std::string frame = "ZCZC " + id + "\r\n" + text + "\r\nNNNN\r\n\n";
    return {frame.begin(), frame.end()};
}

std::optional<CoastalNotice> decodeNavtex(const NoticeBytes& bytes)
{
    const std::string frame(bytes.begin(), bytes.end());
    if (frame.size() <= 20 || frame.compare(0, 5, "ZCZC ") != 0 || frame.compare(9, 2, "\r\n") != 0 ||
        frame.compare(frame.size() - 9, 9, "\r\nNNNN\r\n\n") != 0)
        return {};
    CoastalNotice notice{frame.substr(5, 4), frame.substr(11, frame.size() - 20)};
    if (!validId(notice.id) || !validText(notice.text))
        return {};
    return notice;
}

int navtexDurationMs(const NoticeBytes& bytes)
{
    // M.540-2 Annex II and M.625-4 §§1.2, 4.2. Charge one shift per
    // case change. Spaces, carriage returns and line feeds use either case.
    bool figures = false;
    int signals = bytes.size();
    for (auto ch : bytes) {
        if (ch != ' ' && ch != '\r' && ch != '\n') {
            bool needsFigures = ch < 'A' || ch > 'Z';
            if (figures != needsFigures)
                ++signals;
            figures = needsFigures;
        }
    }
    return 10000 + signals * 140 + 2000;
}

// Local text layout for the body information in M.2010-3 Annex 5,
// Table 27 note. The authority reference is independent of the server ID.
std::string navdatWarningBody(const std::string& origin, const std::string& writtenUtc,
                              const std::string& reference, const std::string& text)
{
    auto singleLine = [](const std::string& value) {
        return value.find_first_not_of(" ") != std::string::npos &&
               std::all_of(value.begin(), value.end(), [](unsigned char ch) { return ch >= 32 && ch <= 126; });
    };
    if (!singleLine(origin) || !singleLine(reference) || text.empty() || writtenUtc.size() != 12 ||
        writtenUtc.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Expected NAVDAT origin, YYYYMMDDHHMM in UTC, authority reference and text");
    int year = std::stoi(writtenUtc.substr(0, 4));
    int month = std::stoi(writtenUtc.substr(4, 2));
    int day = std::stoi(writtenUtc.substr(6, 2));
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    int days[] = {0, 31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!year || !month || month > 12 || !day || day > days[month] ||
        std::stoi(writtenUtc.substr(8, 2)) > 23 || std::stoi(writtenUtc.substr(10)) > 59)
        throw std::invalid_argument("Invalid NAVDAT issue date or time");
    return "SUBJECT=COASTAL WARNING\r\nORIGIN=" + origin + "\r\nWRITTEN_UTC=" + writtenUtc +
           "\r\nREFERENCE=" + reference + "\r\n\r\n" + text;
}

std::vector<NoticeBytes> encodeNavdat(int number, int broadcastCount, int destination, const std::string& text)
{
    if (number < 1 || number > 999 || broadcastCount < 1 || broadcastCount > 15 ||
        (destination && (destination < 100000000 || destination > 999999999)) ||
        text.empty() || text.size() > 0xffffff)
        throw std::invalid_argument("Invalid NAVDAT file");
    int count = countPackets(HEAD_BYTES + text.size());
    if (count > 16383)
        throw std::invalid_argument("Too many NAVDAT packets");

    NoticeBytes file;
    // General or selective ship, safety priority, coastal warning (subject 2).
    append16(file, (destination ? 0x4000 : 0) | 0x1000 | (2 << 6) | (number >> 4));
    file.push_back((number % 16) * 16 + broadcastCount);
    file.push_back(text.size() >> 16);
    append16(file, text.size() & 65535);
    append16(file, count << 2); // Low two bits select plain text.
    file.push_back(0);
    auto address = destination ? std::to_string(destination) + "0" : "0000000000";
    for (int i = 0; i < 10; i += 2)
        file.push_back((address[i] - '0') * 16 + address[i + 1] - '0');
    append16(file, crc16(file, file.size()));
    file.insert(file.end(), text.begin(), text.end());

    std::vector<NoticeBytes> packets(count);
    size_t pos = 0;
    for (int index = 0; index < count; ++index) {
        auto& packet = packets[index];
        int remaining = file.size() - pos;
        bool padded = remaining < DATA_BYTES;
        int useful = padded ? std::min(DATA_BYTES - 2, remaining) : DATA_BYTES;
        int flags = (index == 0 ? 0x4000 : 0) | (index == count - 1 ? 0x2000 : 0);
        append16(packet, flags | ((index % 1024) << 3) | (padded ? 4 : 0));
        if (padded)
            append16(packet, useful);
        packet.insert(packet.end(), file.begin() + pos, file.begin() + pos + useful);
        pos += useful;
        packet.resize(PACKET_BYTES - 2);
        append16(packet, crc16(packet, packet.size()));
    }
    return packets;
}

void NavdatReception::reset()
{
    file.clear();
    nextPacket = 0;
}

NavdatReception::Result NavdatReception::receive(const NoticeBytes& packet, CoastalNotice& notice)
{
    auto invalidate = [&]() {
        reset();
        return INVALID;
    };
    if (packet.size() != PACKET_BYTES || crc16(packet, PACKET_BYTES - 2) != read16(packet, PACKET_BYTES - 2))
        return invalidate();
    int flags = read16(packet, 0);
    bool first = flags & 0x4000;
    bool last = flags & 0x2000;
    bool padded = flags & 4;
    int useful = padded ? read16(packet, 2) : DATA_BYTES;
    // A receiver can join on either toggle. Only a first packet starts
    // a new assembly, so a change within a file invalidates its partial data.
    bool packetToggle = flags & 0x8000;
    if (first) {
        reset();
        toggle = packetToggle;
    }
    if ((flags & 3) || packetToggle != toggle || (!first && nextPacket == 0) || ((flags >> 3) & 1023) != nextPacket % 1024 ||
        useful <= 0 || (padded && useful > DATA_BYTES - 2))
        return invalidate();
    auto begin = packet.begin() + (padded ? 4 : 2);
    file.insert(file.end(), begin, begin + useful);
    if (first) {
        if (useful < HEAD_BYTES || crc16(file, 14) != read16(file, 14))
            return invalidate();
        int word = read16(file, 0);
        int mode = word >> 14;
        messageNumber = ((word & 63) << 4) + (file[2] >> 4);
        bodyLength = (file[3] << 16) | read16(file, 4);
        packetCount = read16(file, 6) >> 2;
        if (mode > 1 || (word & 0x3fc0) != 0x1080 || messageNumber < 1 || messageNumber > 999 ||
            !(file[2] & 15) || !bodyLength || packetCount != countPackets(HEAD_BYTES + bodyLength) ||
            (file[7] & 3) || file[8])
            return invalidate();
        destination = 0;
        for (int i = 0; i < 10; ++i) {
            int digit = (file[9 + i / 2] >> (i % 2 ? 0 : 4)) & 15;
            if (digit > 9 || (i == 9 && digit))
                return invalidate();
            if (i < 9)
                destination = destination * 10 + digit;
        }
        if (mode == 0 ? destination != 0 : destination < 100000000)
            return invalidate();
    }
    ++nextPacket;
    if (last != (nextPacket == packetCount) || file.size() > HEAD_BYTES + static_cast<size_t>(bodyLength))
        return invalidate();
    if (!last)
        return INCOMPLETE;
    if (file.size() != HEAD_BYTES + static_cast<size_t>(bodyLength))
        return invalidate();
    notice = {std::to_string(messageNumber), std::string(file.begin() + HEAD_BYTES, file.end()), destination};
    reset();
    return COMPLETE;
}

} // namespace inet::maritimeradio
