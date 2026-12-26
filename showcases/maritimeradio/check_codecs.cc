// SPDX-License-Identifier: LGPL-3.0-or-later

#include <stdexcept>

#include "ardora/applications/maritimeradio/CoastalNotice.h"
#include "ardora/applications/maritimeradio/RoutineDscCodec.h"

using namespace inet::maritimeradio;

static void require(bool result, const char *why)
{
    if (!result)
        throw std::runtime_error(why);
}

static void checkDsc()
{
    // Independent M.493-16 A1-1b interleave. DX = six phasing symbols, two
    // formats, address 22 49 90 08 20, category, own 22 49 90 08 10,
    // 100 126 90 00 08 90 00 08 117, ECC 109, 117 117. RX begins with
    // 111..104. Seven LSB-first bits then the three-bit zero count.
    DscBytes expected = {
        0x55,0x55,0x5b,0xe7,0xd9,0xbe,0x5d,0xab,0xe6,0xda,0xbe,0x4d,0xbb,0xe7,0x5a,0xbe,
        0x55,0xb1,0xee,0x5b,0x1e,0xc5,0xc6,0x90,0x7b,0x8d,0x07,0xb5,0xad,0xa4,0x11,0xa3,
        0x42,0x95,0x6b,0x27,0x04,0x66,0x90,0xa5,0x8d,0x09,0xc5,0xad,0xa4,0x11,0xa3,0x45,
        0x15,0x6b,0x27,0x04,0x67,0xe5,0x45,0x5a,0xc9,0xc0,0x1d,0xf9,0x11,0x96,0xb5,0xac,
        0x07,0x01,0xc4,0x61,0x19,0x6b,0xae,0x80,0x7b,0x68,0x46,0xae,0xab,0xaa,0xea,0xda
    };
    require(encodeDsc({224990081, 224990082, 8, RQ, true}) == expected, "RQ bytes");
    auto call = decodeDsc(expected);
    require(call && call->destination == 224990082 && call->source == 224990081 && call->channel == 8,
            "RQ identities or working channel");
    for (size_t i = 0; i < expected.size() * 8; ++i) {
        auto changed = expected;
        changed[i / 8] ^= 1 << (i % 8);
        require(!decodeDsc(changed), "Damaged DSC sequence accepted");
    }
    for (bool able : {true, false}) {
        auto reply = decodeDsc(encodeDsc({224990082, 224990081, 72, BQ, able}));
        require(reply && reply->eos == BQ && reply->channel == 72 && reply->able == able, "Reply mismatch");
    }
}

static void checkNavdat()
{
    // 20 useful data bytes. CRC values independently obtained with Python
    // binascii.crc_hqx(data, 0), first on the 14-byte head, then on 318 bytes.
    NoticeBytes expected = {
        0x60, 0x04, 0, 0x14, 0x10, 0x80, 0x11, 0, 0, 4, 0, 4, 0, 0, 0, 0, 0, 0, 0x1a, 0x5b, 'T','E','S','T'
    };
    expected.resize(318);
    expected.push_back(0xa6);
    expected.push_back(0xf9);
    auto packets = encodeNavdat(1, 1, 0, "TEST");
    require(packets.size() == 1 && packets.front() == expected, "NAVDAT single packet");
    NavdatReception receiver;
    CoastalNotice notice;
    require(receiver.receive(expected, notice) == NavdatReception::COMPLETE &&
            notice.id == "1" && notice.text == "TEST", "NAVDAT short decode");
    for (auto [length, count] : {std::pair{298, 1}, {299, 2}, {300, 1}, {301, 2}, {616, 2}, {323569, 1025}}) {
        std::string text(length, 'A');
        text.back() = 'B';
        packets = encodeNavdat(999, 15, 224990082, text);
        require(static_cast<int>(packets.size()) == count, "Padded tail length");
        for (int i = 0; i < count; ++i)
            require(receiver.receive(packets[i], notice) == (i + 1 == count ? NavdatReception::COMPLETE :
                    NavdatReception::INCOMPLETE), "NAVDAT framing");
        require(notice.id == "999" && notice.destination == 224990082 && notice.text == text,
                "NAVDAT reassembly");
    }
    require(receiver.receive(packets[0], notice) == NavdatReception::INCOMPLETE, "First packet");
    require(receiver.receive(packets[2], notice) == NavdatReception::INVALID, "Packet gap ignored");
    require(receiver.receive(packets.back(), notice) == NavdatReception::INVALID, "Orphan tail");
    auto badHead = expected;
    badHead[18] ^= 1;
    badHead[318] = 0x02; // Correct outer CRC for the damaged message head.
    badHead[319] = 0x63;
    require(receiver.receive(badHead, notice) == NavdatReception::INVALID, "Message head CRC ignored");
    expected[25] ^= 1;
    require(receiver.receive(expected, notice) == NavdatReception::INVALID, "Packet CRC ignored");
}

int main()
{
    checkDsc();
    checkNavdat();
    std::string frame = "ZCZC XA01\r\nTEST\r\nNNNN\r\n\n";
    NoticeBytes bytes(frame.begin(), frame.end());
    require(encodeNavtex("XA01", "TEST") == bytes && navtexDurationMs(bytes) == 15640, "NAVTEX frame");
    auto notice = decodeNavtex(bytes);
    require(notice && notice->id == "XA01" && notice->text == "TEST", "NAVTEX text");
    bytes.pop_back();
    require(!decodeNavtex(bytes), "Incomplete NAVTEX trailer accepted");
}
