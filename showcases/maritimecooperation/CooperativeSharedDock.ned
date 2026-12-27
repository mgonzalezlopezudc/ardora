// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecooperation;

import ardora.applications.underwatercooperation.CooperativePositionProbe;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeSharedDock
{
    parameters:
        bool lifecycleScenario = default(false);
        @display("bgb=560,320");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        dock: StandardHost {
            @display("p=410,190;i=ardora/detailed/underwater_dock");
        }
        vehicle[3]: StandardHost {
            @display("p=150,120,column,70;i=ardora/detailed/auv");
        }
        probe[3]: CooperativePositionProbe {
            firstMobility = "^.dock.mobility";
            secondMobility = "^.vehicle[" + string(index) + "].mobility";
            @display("p=165,40,row,85;is=s");
        }
        scenario: ScenarioManager if lifecycleScenario {
            @display("p=365,50;is=s");
        }
}
