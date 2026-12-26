// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_COASTALNOTICE_H
#define __ARDORA_COASTALNOTICE_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace inet::maritimeradio {

using NoticeBytes = std::vector<uint8_t>;

// One service episode has one shore transmitter and one file, possibly
// repeated. A completed notice owns its content across subsequent repeats.
struct CoastalNotice
{
    std::string id;
    std::string text;
    int destination = 0;
};

NoticeBytes encodeNavtex(const std::string& id, const std::string& text);
std::optional<CoastalNotice> decodeNavtex(const NoticeBytes& bytes);
int navtexDurationMs(const NoticeBytes& bytes);

constexpr int NAVDAT_FRAME_MS = 400;
std::string navdatWarningBody(const std::string& origin, const std::string& writtenUtc,
                              const std::string& reference, const std::string& text);
std::vector<NoticeBytes> encodeNavdat(int number, int broadcastCount, int destination, const std::string& text);

class NavdatReception
{
  private:
    NoticeBytes file;
    int nextPacket = 0;
    bool toggle = false;
    int packetCount = 0;
    int bodyLength = 0;
    int messageNumber = 0;
    int destination = 0;

    void reset();

  public:
    enum Result { INVALID, INCOMPLETE, COMPLETE };
    Result receive(const NoticeBytes& packet, CoastalNotice& notice);
};

} // namespace inet::maritimeradio
#endif
