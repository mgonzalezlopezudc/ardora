// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

// Bounded two-exchange motion-aware clock fit.
simple LiveSync extends OceanPeer
{
    parameters:
        bool dropFirst = default(false); // Suppress first received reply as a loss control.
        @signal[clockFitReady](type=bool);
        @class(LiveSync);
}
