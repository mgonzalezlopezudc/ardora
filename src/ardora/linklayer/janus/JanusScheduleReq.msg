// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.common.TagBase;

namespace inet::janus;

// Local application request. An announcement ID is nonzero and increases
// across announcements. Its one follow-up uses the same ID.
class JanusScheduleReq extends TagBase
{
    uint64_t announcementId;
    bool followUp = false;
}

// Internal request for one four-chip acoustic tone before a reservation.
class JanusWakeToneReq extends TagBase
{
    int index; // 0 lower edge, 1 centre, 2 upper edge.
}
