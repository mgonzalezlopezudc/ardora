// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Maps the Link ID of a VDES frame to the modeled information block size, bandwidth and
// burst duration. Airtime includes training and ramp symbols.
//
module VdesTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        int satelliteSpreadingCode = default(0); // SS0 or SS1 for satellite training sequences.
        @class(VdesTransmitter);
        @display("i=ardora/block/rf_tx");
}
