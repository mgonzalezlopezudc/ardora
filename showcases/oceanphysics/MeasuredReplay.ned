// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.oceanphysics;

import ardora.showcases.acousticmodems.WaveformPerEnergy;
import ardora.physicallayer.wireless.acoustic.AcousticMultipathMeasurement;

network MeasuredReplay extends WaveformPerEnergy
{
    submodules:
        measurement: AcousticMultipathMeasurement { radioModule = "^.receiver"; }
}
