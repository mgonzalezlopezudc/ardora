// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.acoustic;

// Half-duplex acoustic IPv4 interface. The default MAC uses unslotted
// transmission without carrier sensing or acknowledgements. Use the same
// framing profile for all peers on a decodable acoustic channel.
// The default band and power are reference simulation parameters.
module AcousticInterface extends AcousticInterfaceBase
{
    parameters:
        mac.typename = default("AckingMac");
        mac.bitrate = this.bitrate;
        mac.mtu = default(256B);
        mac.headerLength = default(23B);
        mac.useAck = default(false);
        mac.fullDuplex = default(false);
        mac.promiscuous = default(false);
}
