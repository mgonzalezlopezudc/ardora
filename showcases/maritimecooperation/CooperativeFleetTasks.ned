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
        @display("bgb=640,320");
        @figure[water](type=rectangle; pos=0,0; size=640,320; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=65,38;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=575,38;is=s");
        }
        vehicle[fleetSize]: StandardHost {
            @display("p=160,150,ring,160,44;i=ardora/detailed/auv");
        }
        probe[fleetSize == 4 ? 6 : 3]: CooperativePositionProbe {
            @display("p=210,38,m,3,110,62;is=s");
            firstMobility = index == 2 || index == 4 ? "^.vehicle[1].mobility" : index == 5 ? "^.vehicle[2].mobility" : "^.vehicle[0].mobility";
            secondMobility = index == 0 ? "^.vehicle[1].mobility" : index < 3 ? "^.vehicle[2].mobility" : "^.vehicle[3].mobility";
        }
        scenario: ScenarioManager if lifecycleScenario {
            @display("p=320,268;is=s");
        }
}
