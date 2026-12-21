// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.examples.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.common.medium.UnitDiskRadioMedium;

// The buoy has separate acoustic and surface radio interfaces. The surface
// medium uses an idealized range model and is independent of the acoustic medium.
network AcousticToRadio
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        surfaceMedium: UnitDiskRadioMedium;
        sensor: StandardHost {
            @display("i=ardora/detailed/sensor");
        }
        buoy: StandardHost {
            @display("i=ardora/detailed/buoy");
        }
        shore: StandardHost {
            @display("i=ardora/detailed/shore");
        }
}
