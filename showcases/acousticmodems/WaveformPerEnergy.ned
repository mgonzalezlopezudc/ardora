// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.acousticmodems;

import inet.mobility.static.StationaryMobility;
import inet.power.storage.SimpleEpEnergyStorage;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;
import ardora.physicallayer.wireless.acousticper.AcousticPerMedium;
import ardora.physicallayer.wireless.acousticper.AcousticPerRadio;

network WaveformPerEnergy
{
    submodules:
        radioMedium: AcousticPerMedium;
        sourcePosition: StationaryMobility;
        receiverPosition: StationaryMobility;
        energyStorage: SimpleEpEnergyStorage;
        source: AcousticPerRadio { antenna.mobilityModule = "^.^.sourcePosition"; }
        receiver: AcousticPerRadio { antenna.mobilityModule = "^.^.receiverPosition"; }
        generator: ActivePacketSource;
        sink: PassivePacketSink;
    connections allowunconnected:
        generator.out --> source.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
