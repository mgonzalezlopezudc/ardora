// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.acoustic;

import inet.linklayer.common.WirelessInterface;

// Common queue, band and radio settings for the acoustic IPv4 interfaces.
module AcousticInterfaceBase extends WirelessInterface
{
    parameters:
        double bitrate @unit(bps) = default(1000bps); // Data rate used to translate a packet length into airtime.
        double centerFrequency @unit(Hz) = default(11520Hz); // Center of the operating frequency band.
        double bandwidth @unit(Hz) = default(4160Hz); // Width of the operating frequency band.
        energySourceModule = default("");
        queue.typename = default("DropTailQueue");
        queue.packetCapacity = default(8);
        radio.typename = default("GenericRadio");
        radio.signalAnalogRepresentation = default("dimensional");
        radio.transmitter.bitrate = this.bitrate;
        radio.transmitter.headerLength = default(96b);
        radio.transmitter.preambleDuration = default(0.1s);
        radio.transmitter.analogModel.centerFrequency = this.centerFrequency;
        radio.transmitter.analogModel.bandwidth = this.bandwidth;
        radio.transmitter.analogModel.power = default(1uW);
        radio.receiver.typename = default("AcousticReceiver");
        radio.receiver.analogModel.defaultCenterFrequency = this.centerFrequency;
        radio.receiver.analogModel.defaultBandwidth = this.bandwidth;
        radio.receiver.analogModel.defaultSensitivity = default(-120dBm);
        @display("i=ardora/block/acoustic_nic");
}
