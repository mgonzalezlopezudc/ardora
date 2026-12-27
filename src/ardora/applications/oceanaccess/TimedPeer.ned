// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceanaccess;

// The reference is node 1. Clients 2..5 fit their local clocks from three
// beacons before an optional arrival slot or a passive listening trial.
simple TimedPeer extends OceanPeer
{
    parameters:
        double clockQuantum @unit(s) = default(1us); // Positive clock scheduling granularity, must match the host clock.
        bool synchronize = default(false); // Enable beaconing (reference) or fitting (client).
        int exchanges = default(1); // One to three offset probes with six seconds between probes.
        int lostReply = default(0); // Ignore reply index 1..3, zero disables.
        double lifetime @unit(s) = default(30s); // Positive exclusive expiry in local seconds.
        double extraOutbound @unit(s) = default(0s); // Additional request transport delay at reference, 0..100 ms.
        double arrival @unit(s) = default(0s); // First-bit target on reference timeline, zero disables.
        double delayBound @unit(s) = default(0s); // Nonnegative one-way propagation estimate.
        double guard @unit(s) = default(0s); // Nonnegative guard added to arrival.
        double uncertainty @unit(s) = default(0s); // Nonnegative per-link time error, guard is at least twice this.
        double fallbackArrival @unit(s) = default(0s); // One later opportunity, zero disables.
        double pulseTime @unit(s) = default(0s); // Positive emission time, zero disables.
        double listenTime @unit(s) = default(0s); // Positive beginning of a one-second survey, zero disables.
        double window @unit(s) = default(10ms); // Positive averaging window, at most 1 s.
        double threshold @unit(W) = default(1pW); // Positive in-band power threshold.
        bool suppressReport = default(false); // Retain detection locally.
        @class(TimedPeer);
}
