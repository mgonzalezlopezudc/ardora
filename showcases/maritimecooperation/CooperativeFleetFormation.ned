// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecooperation;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.common.scenario.ScenarioManager;
import ardora.applications.underwatercooperation.CooperativePositionProbe;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeFleetFormation
{
    parameters:
        bool lifecycleScenario = default(false);
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        node[3]: StandardHost {
            @display("i=ardora/detailed/auv");
        }
        probe[3]: CooperativePositionProbe {
            firstMobility = index == 2 ? "^.node[1].mobility" : "^.node[0].mobility";
            secondMobility = index == 0 ? "^.node[1].mobility" : "^.node[2].mobility";
        }
        scenario: ScenarioManager if lifecycleScenario;
}
