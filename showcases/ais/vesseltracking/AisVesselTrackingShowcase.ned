// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais.vesseltracking;

import inet.common.scenario.ScenarioManager;
import ardora.showcases.ais.trafficdensity.AisTrafficDensity;

// Uses scheduled scenario events to exercise tracking as the receiver's observations of
// the fleet change over time.
//
network AisVesselTrackingShowcase extends AisTrafficDensity
{
    submodules:
        scenarioManager: ScenarioManager {
            @display("p=705,55;is=s");
        }
}
