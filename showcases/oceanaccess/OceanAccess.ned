// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.oceanaccess;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.common.scenario.ScenarioManager;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Independent trials share a fixed, direct-path modem profile.
network OceanAccess
{
    parameters:
        int count = default(2);
    submodules:
        configurator: Ipv4NetworkConfigurator;
        scenarioManager: ScenarioManager;
        acousticMedium: AcousticRadioMedium;
        peer[count]: StandardHost;
}
