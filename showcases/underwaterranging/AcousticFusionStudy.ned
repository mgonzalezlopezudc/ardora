// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.underwaterranging;

import ardora.applications.ranging.exchange.SyntheticRangingEndpoint;
import ardora.applications.ranging.exchange.UnderwaterNavigationSensor;
import ardora.applications.ranging.exchange.UnderwaterPositionFusion;
import ardora.applications.ranging.exchange.UnderwaterWaypointController;
import inet.clock.model.SettableClock;
import inet.common.scenario.ScenarioManager;
import inet.mobility.contract.IMobility;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;

module FusionVehicle
{
    parameters:
        bool enableWaypointController = default(false);
        @networkNode;
        @display("i=ardora/detailed/auv");
    submodules:
        mobility: <default("MarineTraceMobility")> like IMobility;
        clock: SettableClock;
        radio: GenericRadio {
            antenna.mobilityModule = "^.^.mobility";
        }
        endpoint: SyntheticRangingEndpoint {
            initiator = true;
            acquisitionMode = "sequential";
            timestampAtMidpoint = true;
        }
        sensor: UnderwaterNavigationSensor;
        fusion: UnderwaterPositionFusion;
        controller: UnderwaterWaypointController if enableWaypointController;
    connections allowunconnected:
        endpoint.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> endpoint.radioIn;
}

network AcousticFusionStudy
{
    parameters:
        @display("bgb=600,400");
    submodules:
        radioMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        vehicle: FusionVehicle {
            @display("p=300,210;i=ardora/detailed/auv");
        }
        anchor[4]: RuntimeRangingAnchor {
            @display("p=100,100,m,2,400,200;i=ardora/detailed/anchor");
        }
}
