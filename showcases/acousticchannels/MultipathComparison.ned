// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.acousticchannels;

import ardora.physicallayer.wireless.acoustic.AcousticMultipathMeasurement;

network MultipathComparison extends AcousticChannelComparison
{
    submodules:
        measurement: AcousticMultipathMeasurement {
            radioModule = "^.receiver";
            @display("p=455,35;is=s");
        }
}
