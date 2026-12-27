// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.oceannavigation;

import ardora.applications.ranging.exchange.SyntheticRangingEndpoint;
import ardora.applications.oceannavigation.NavigationSensors;
import ardora.applications.oceannavigation.NavigationScorer;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.showcases.underwaterranging.RuntimeRangingAnchor;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.generic.GenericRadio;

module SurveyVehicle extends StandardHost
{
    submodules:
        rangingRadio: GenericRadio {
            antenna.mobilityModule = "^.^.mobility";
        }
        endpoint: SyntheticRangingEndpoint {
            initiator = true;
            acquisitionMode = "sequential";
            timestampAtMidpoint = true;
            recordRequests = true;
        }
        sensors: NavigationSensors;
        scorer: NavigationScorer;
    connections allowunconnected:
        endpoint.radioOut --> rangingRadio.upperLayerIn;
        rangingRadio.upperLayerOut --> endpoint.radioIn;
}

network OceanNavigation
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        rangingMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        vehicle: SurveyVehicle;
        partner: StandardHost;
        anchor[4]: RuntimeRangingAnchor;
}
