//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package ardora.examples.mobility.maritime;

import ardora.mobility.single.VesselTrackMobility;

// Records the three scene coordinates of a vessel following a GNSS track for comparison
// with the input trajectory.
//
simple SyntheticVesselMobility extends VesselTrackMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene x coordinate in metres along the replayed track.
        @statistic[positionY](source=yCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene y coordinate in metres along the replayed track.
        @statistic[positionZ](source=zCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene altitude in metres along the replayed track.
}
