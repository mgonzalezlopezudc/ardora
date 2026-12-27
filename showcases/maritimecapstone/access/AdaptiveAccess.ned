// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.maritimecapstone.access;

import ardora.applications.ranging.AdaptiveAcousticAccess;
import ardora.showcases.maritimecapstone.SmartOceanObservatory;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network AdaptiveAccess extends SmartOceanObservatory
{
    submodules:
        primaryMedium: AcousticRadioMedium {
            @display("p=525,145;is=s");
        }
        controller: AdaptiveAcousticAccess {
            @display("p=635,145;is=s");
            sourceModule = "^.source.app[0]";
            sinkModule = "^.gateway.app[0]";
        }
}
