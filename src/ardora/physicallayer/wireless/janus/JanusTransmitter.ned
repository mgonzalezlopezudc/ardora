// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Models the acoustic burst duration of a baseline JANUS message from the preamble and
// encoded data chip counts. Use the same bandwidth as the containing radio.
//
module JanusTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        bool referenceV3 = default(false); // Reference modem v3 trailing-zero framing, including class 016-00 raw cargo.
        bool tukeyWindow = default(false); // ANEP-87 A v2 §2.1.9 amplitude taper in the transmitted symbol model.
        double bandwidth @unit(Hz) = default(parent.bandwidth); // The containing radio's supported bandwidth, used to derive baseline timing.
        @class(JanusTransmitter);
        @display("i=ardora/block/acoustic_tx");
}
