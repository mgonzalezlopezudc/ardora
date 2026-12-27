// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.oceantransfer;

import ardora.showcases.underwateroptical.ThreeBearerSurvey;
import ardora.power.consumer.SurveyPropulsionEnergyConsumer;
import inet.common.scenario.ScenarioManager;
import inet.power.storage.IdealEpEnergyStorage;

// Use the same prescribed manoeuvre in every mobile comparison.
network TransferSurvey extends ThreeBearerSurvey
{
    submodules:
        scenario: ScenarioManager {
            script = default(xml("<scenario/>"));
            @display("p=245,40");
        }
        energyStorage: IdealEpEnergyStorage {
            @display("p=100,40");
        }
        propulsion: SurveyPropulsionEnergyConsumer {
            @display("p=175,40");
        }
}
