// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;

// ANEP-87 A v2 Table III. Explicit centerFrequency and bandwidth override the presets.
module JanusRadio extends Radio
{
    parameters:
        @class(JanusRadio);
        string band @enum("A","B","C","D","E") = default("A");
        int chipMultiplier = default(1); // Dyadic stretch of preamble and data chips.
        double centerFrequency @unit(Hz) = default(band == "B" ? 6000Hz : band == "C" ? 9700Hz : band == "D" ? 14080Hz : band == "E" ? 28000Hz : 11520Hz);
        double bandwidth @unit(Hz) = default(band == "B" ? 2080Hz : band == "C" ? 2600Hz : band == "E" ? 6500Hz : 4160Hz);
        signalAnalogRepresentation = "dimensional";
        initialRadioMode = default("receiver");
        transmitter.typename = default("JanusTransmitter");
        receiver.typename = default("JanusReceiver");
        transmitter.bandwidth = this.bandwidth;
        transmitter.analogModel.centerFrequency = this.centerFrequency;
        transmitter.analogModel.bandwidth = this.bandwidth;
        receiver.analogModel.defaultCenterFrequency = this.centerFrequency;
        receiver.analogModel.defaultBandwidth = this.bandwidth;
        @display("i=ardora/block/acoustic_radio");
}
