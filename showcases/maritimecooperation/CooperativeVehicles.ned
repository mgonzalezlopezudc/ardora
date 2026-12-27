// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecooperation;

import ardora.applications.underwatercooperation.CooperativePositionProbe;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeVehicles
{
    parameters:
        bool lifecycleScenario = default(false);
        @display("bgb=560,320");
        @figure[water](type=rectangle; pos=0,0; size=560,320; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        first: StandardHost {
            @display("p=160,180;i=ardora/detailed/auv");
        }
        second: StandardHost {
            @display("p=400,180;i=ardora/detailed/auv");
        }
        probe: CooperativePositionProbe {
            firstMobility = "^.first.mobility";
            secondMobility = "^.second.mobility";
            @display("p=230,40;is=s");
        }
        scenario: ScenarioManager if lifecycleScenario {
            @display("p=360,52;is=s");
        }
}
