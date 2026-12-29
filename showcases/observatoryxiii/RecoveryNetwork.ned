// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryxiii;

import ardora.showcases.observatoryxii.WarningNetwork;
import inet.common.scenario.ScenarioManager;

network RecoveryNetwork extends WarningNetwork
{
    submodules:
        scenarioManager: ScenarioManager {
            @display("p=410,65;is=s");
        }
}
