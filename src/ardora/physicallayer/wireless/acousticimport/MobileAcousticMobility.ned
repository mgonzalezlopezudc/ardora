// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acousticimport;

import ardora.mobility.single.MarineTraceMobility;

// Plays the validated line owned by a version 2 acoustic dataset.
simple MobileAcousticMobility extends MarineTraceMobility
{
    parameters:
        string channelDataModule; // Path to the shared AcousticChannelData instance for this medium.
        string endpointId; // Dataset identifier of the endpoint whose motion is replayed.
        is3D = default(true);
        nodeId = default(0);
        @class(MobileAcousticMobility);
        @display("i=ardora/block/ocean_current");
}
