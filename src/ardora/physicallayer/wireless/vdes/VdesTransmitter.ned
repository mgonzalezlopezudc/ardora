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
        // Attach the encoder input and scrambled channel bits to the transmission.
        // Terrestrial frames also include the syncword and encoded Link ID.
        // Reception and radio timing continue to use the packet-level model.
        bool encodeBits = default(false);
        // ASM and VDE-TER only. Retain the ideal symbols and pulse-shaped
        // complex envelope from training through data. Implies encodeBits.
        bool encodeBaseband = default(false);
        // Add phase modulation to the separate baseband rise trace.
        // Has no effect unless encodeBaseband is enabled.
        bool modulateRamp = default(false);
        int satelliteSpreadingCode = default(0); // SS0 or SS1 for satellite training sequences.
        @class(VdesTransmitter);
        @display("i=ardora/block/rf_tx");
}
