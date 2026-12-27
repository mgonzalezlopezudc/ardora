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
        @display("bgb=640,320");
        @figure[water](type=rectangle; pos=0,0; size=640,320; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=65,38;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=575,38;is=s");
        }
        node[3]: StandardHost {
            @display("p=160,125,ring,160,52;i=ardora/detailed/auv");
        }
        probe[3]: CooperativePositionProbe {
            @display("p=210,38,row,110;is=s");
            firstMobility = index == 2 ? "^.node[1].mobility" : "^.node[0].mobility";
            secondMobility = index == 0 ? "^.node[1].mobility" : "^.node[2].mobility";
        }
        scenario: ScenarioManager if lifecycleScenario {
            @display("p=320,268;is=s");
        }
}
