// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecooperation;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import ardora.applications.underwatercooperation.CooperativePositionProbe;
import inet.common.scenario.ScenarioManager;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeFleetTasks
{
    parameters:
        int fleetSize = default(3);
        bool lifecycleScenario = default(false);
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        vehicle[fleetSize]: StandardHost {
            @display("i=ardora/detailed/auv");
        }
        probe[fleetSize == 4 ? 6 : 3]: CooperativePositionProbe {
            firstMobility = index == 2 || index == 4 ? "^.vehicle[1].mobility" : index == 5 ? "^.vehicle[2].mobility" : "^.vehicle[0].mobility";
            secondMobility = index == 0 ? "^.vehicle[1].mobility" : index < 3 ? "^.vehicle[2].mobility" : "^.vehicle[3].mobility";
        }
        scenario: ScenarioManager if lifecycleScenario;
}
