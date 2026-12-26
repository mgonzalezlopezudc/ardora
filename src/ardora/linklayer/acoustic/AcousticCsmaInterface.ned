// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.acoustic;

// Acoustic interface using locally sensed CSMA with a bounded queue.
// The no-ACK profile uses an abstract frame and requires homogeneous peers.
// IPv4 and UDP checksums must be computed when serializing complete frames.
module AcousticCsmaInterface extends AcousticInterfaceBase
{
    parameters:
        mac.typename = default("CsmaCaMac");
        mac.bitrate = this.bitrate;
        mac.mtu = default(256);
        mac.headerLength = default(17B);
        mac.useAck = default(false);
        mac.fcsMode = default("computed");
        mac.slotTime = default(0.1s);
        mac.cwMin = default(3);
        mac.cwMax = default(3);
        mac.cwMulticast = default(3);
}
