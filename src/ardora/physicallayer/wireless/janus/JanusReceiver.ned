// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Reuses generic reception decisions with a configurable minimum SNIR.
module JanusReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        bool chipDecoding = default(false); // Compare per-chip energy in the active frequency slot and correct erasures.
        double energyDetection @unit(dBm) = default(-87dBm); // Received power threshold for declaring the listening band busy.
        snirThreshold = default(3dB);
        snirThresholdMode = "min";
        @class(JanusReceiver);
        @display("i=ardora/block/acoustic_rx");
}
