// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.common.pathloss;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Replays basic transmission loss between a fixed station and a vessel
// following a straight track parallel to the scene X axis. Interpolates
// total loss in dB over position and frequency. Use an unrestricted medium.
// The table must cover the entire route and frequency band.
module CoastalTrackPathLoss extends Module like IPathLoss
{
    parameters:
        xml profile; // coastalTrack with shoreX, shoreY, shoreZ, trackY, trackZ (m), lowHz and highHz. Each sample has x (m), lowDb and highDb.
        @class(CoastalTrackPathLoss);
        @display("i=ardora/block/path_loss");
}
