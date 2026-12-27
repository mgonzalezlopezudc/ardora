// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.linklayer.oceanmac;

import ardora.linklayer.acoustic.AcousticInterfaceBase;

// Half-duplex acoustic interface for R-MAC peers using static IPv4 address
// resolution. All peers use the same bitrate, framing, MTU and cycle lengths.
module RMacInterface extends AcousticInterfaceBase
{
    parameters:
        mac.typename = "RMac";
        mac.bitrate = this.bitrate;
        bitrate = default(52800bps);
        radio.transmitter.preambleDuration = default(0s);
        radio.switchingTimes = "ms 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
}
