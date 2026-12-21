// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.maritimecapstone.access;

import ardora.applications.ranging.AdaptiveAcousticAccess;
import ardora.showcases.maritimecapstone.SmartOceanObservatory;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network AdaptiveAccess extends SmartOceanObservatory
{
    submodules:
        primaryMedium: AcousticRadioMedium;
        controller: AdaptiveAcousticAccess {
            sourceModule = "^.source.app[0]";
            sinkModule = "^.gateway.app[0]";
        }
}
