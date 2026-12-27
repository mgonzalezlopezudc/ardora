// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceanaccess;

// Three-link, single-observation forwarding trial. Only the origin can start recovery.
simple VoidPeer extends OceanPeer
{
    parameters:
        int depthMm; // Nonnegative local depth below the surface in millimetres.
        bool origin = default(false); // Generate one sample.
        bool sink = default(false); // Terminate a directed sample here.
        double helloTime @unit(s); // Nonnegative time of the discovery broadcast.
        double offerTime @unit(s) = default(1s); // Nonnegative offer time.
        double lifetime @unit(s) = default(2s); // Positive lifetime since hello receipt.
        @class(VoidPeer);
}
