// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryviiimac;

import ardora.linklayer.acoustic.AcousticInterfaceBase;

// Fixed-band, half-duplex acoustic interface with learned wake schedules.
module UwanIpv4Interface extends AcousticInterfaceBase
{
    parameters:
        mac.typename = "ardora.applications.observatoryviiimac.UwanIpv4";
        mac.bitrate = this.bitrate;
        bitrate = default(52800bps);
        radio.transmitter.preambleDuration = default(0s);
        radio.switchingTimes = "ms 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
}
