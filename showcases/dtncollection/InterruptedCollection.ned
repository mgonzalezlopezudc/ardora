// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.dtncollection;

import inet.common.scenario.ScenarioManager;

// Interrupt just the relay's bundle agent after the collection contact.
network InterruptedCollection extends DtnCollection
{
    submodules:
        scenarioManager: ScenarioManager {
            @display("p=310,60;is=s");
        }
}
