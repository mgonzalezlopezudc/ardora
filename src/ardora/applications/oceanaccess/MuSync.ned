// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

// MU-Sync cluster member and optional downstream head. Fit updates discipline the host's SettableClock.
simple MuSync extends OceanPeer
{
    parameters:
        int parentId = default(0); // Zero identifies the reference.
        string children = default(""); // Space-separated node IDs.
        int samples = default(5);
        double firstRound @unit(s) = default(1s);
        double period @unit(s) = default(30s);
        double spacing @unit(s) = default(1s);
        double turnaround @unit(s) = default(50ms);
        double publicationSpacing @unit(s) = default(50ms);
        double lifetime @unit(s) = default(38s);
        double residualLimit @unit(s) = default(500us);
        int silenceRound = default(0);
        int dropProbe = default(0); // One-based index within each round.
        @signal[clockFitReady](type=bool);
        @signal[fitResidual](type=double;unit=s);
        @class(MuSync);
}
