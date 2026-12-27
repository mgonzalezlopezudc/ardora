// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceanaccess;

// Asynchronous no-ACK, single-offer distance-aware access over acoustic UDP.
simple DistanceAccess extends OceanPeer
{
    parameters:
        int target = default(0); // Other peer 1..255 or zero for receiver only.
        double offerTime @unit(s) = default(1s); // Nonnegative local offer time.
        double maxDelay @unit(s) = default(100ms); // Positive upper bound T.
        double minHandshake @unit(s) = default(160ms); // In (0, 2T].
        double interferenceMargin @unit(s) = default(10ms); // Delta D / c in [0,T].
        double airtime @unit(s) = default(10ms); // Positive time for one complete frame.
        bool loseFirstCts = default(false); // Ignore the first matching clearance.
        bool retry = default(true); // Permit one retry with seeded backoff.
        @class(DistanceAccess);
}
