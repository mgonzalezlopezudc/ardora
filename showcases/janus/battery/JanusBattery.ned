// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.janus.battery;

import ardora.examples.janus.JanusNetwork;
import inet.power.storage.SimpleEpEnergyStorage;
import ardora.power.consumer.SignalEpEnergyConsumer;

// The detector and decoder share one dedicated battery. The transmitting
// station has its own supply and the receiver radio represents the detector.
network JanusBattery extends JanusNetwork
{
    submodules:
        energyStorage: SimpleEpEnergyStorage {
            @display("p=500,200;is=s");
        }
        decoder: SignalEpEnergyConsumer {
            @display("p=400,200;is=s");
            deviceModule = "^.node[1].mac";
            powerSignal = "decoderPower";
            initialPower = 0W; // JanusMac announces the detector load during initialization.
        }
}
