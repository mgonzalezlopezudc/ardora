// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.field;

import ardora.showcases.underwaterrouting.UnderwaterRoutingComparison;
import inet.common.scenario.ScenarioManager;

// The relays compete to forward each broadcast. A failed relay cannot overhear
// or suppress its peer. The crash uses an INET lifecycle operation.
network Reef extends UnderwaterRoutingComparison
{
    submodules:
        scenario: ScenarioManager {
            @display("p=315,38;is=s");
        }
}
