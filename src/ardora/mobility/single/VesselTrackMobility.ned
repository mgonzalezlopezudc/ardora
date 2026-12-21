// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.mobility.single;

import inet.mobility.single.GnssTrackMobility;

// Turns the vessel icon along the projected track on an equirectangular chart.
simple VesselTrackMobility extends GnssTrackMobility
{
    parameters:
        bool updateDisplayStringIconRotation = default(false);
        @class(VesselTrackMobility);
}
