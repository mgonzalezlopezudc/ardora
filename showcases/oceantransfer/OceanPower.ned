// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.oceantransfer;

import ardora.showcases.acousticchannels.ScheduledListening;
import ardora.applications.oceantransfer.AddressWakeController;
import ardora.applications.oceantransfer.HarvestController;
import inet.power.storage.SimpleEpEnergyStorage;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.source.ActivePacketSource;

network WakeTrial extends ScheduledListening
{
    submodules:
        caller: ActivePacketSource {
            @display("p=68,94");
        }
        wakeTx: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            @display("p=165,94");
        }
        detector: GenericRadio if !scheduled {
            antenna.mobilityModule = "^.^.buoyPosition";
            @display("p=455,94");
        }
        controller: AddressWakeController if !scheduled {
            radioModule = "^.receiver";
            @display("p=572,94");
        }
    connections allowunconnected:
        caller.out --> wakeTx.upperLayerIn;
        detector.upperLayerOut --> controller.in if !scheduled;
}

network HarvestTrial
{
    submodules:
        store: SimpleEpEnergyStorage {
            @display("p=100,100");
        }
        controller: HarvestController {
            storageModule = "^.store";
            @display("p=250,100");
        }
}
