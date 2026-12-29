// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.acousticsensitivity;

import ardora.node.janusper.JanusPerNode;
import ardora.physicallayer.wireless.acoustic.AcousticMultipathMeasurement;
import ardora.physicallayer.wireless.acousticper.AcousticPerMedium;

network JanusLink
{
    parameters:
        bool competing = default(false);
    submodules:
        radioMedium: AcousticPerMedium;
        source: JanusPerNode;
        destination: JanusPerNode;
        other: JanusPerNode if competing;
        measurement: AcousticMultipathMeasurement { radioModule = "^.destination.radio"; }
}
