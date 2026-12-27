// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.linklayer.oceanmac;

import ardora.linklayer.acoustic.AcousticInterfaceBase;

// Fixed-band, half-duplex acoustic interface with learned wake schedules.
module UwanInterface extends AcousticInterfaceBase
{
    parameters:
        mac.typename = "Uwan";
        mac.bitrate = this.bitrate;
        bitrate = default(52800bps);
        radio.transmitter.preambleDuration = default(0s);
        radio.switchingTimes = "ms 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
}
