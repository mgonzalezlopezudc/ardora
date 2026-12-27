// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.maritimecapstone.delivery;

import inet.common.scenario.ScenarioManager;
import ardora.showcases.maritimecapstone.SmartOceanObservatory;

// Interrupt the bundle agent independently of the UDP convergence layer.
network RestartObservatory extends SmartOceanObservatory
{
    submodules:
        scenarioManager: ScenarioManager {
            @display("p=600,145;is=s");
        }
}
