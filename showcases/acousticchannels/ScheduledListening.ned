// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.acousticchannels;

import ardora.physicallayer.wireless.acoustic.AcousticListenSchedule;
import inet.power.storage.IdealEpEnergyStorage;

// The receiver has its own supply. No transmitter power is charged to it.
network ScheduledListening extends AcousticChannelComparison
{
    parameters:
        bool scheduled = default(true);
    submodules:
        supply: IdealEpEnergyStorage {
            @display("p=585,35;is=s");
        }
        schedule: AcousticListenSchedule if scheduled {
            radioModule = "^.receiver";
            @display("p=455,35;is=s");
        }
}
