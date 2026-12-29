// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryxiv;

import ardora.applications.maritimedtnvde.MarineUnifiedMultiBearerGateway;

// A single FIFO survey. The allowance charges estimated attempt costs once
// at handoff. State-based radio energy is measured independently.
simple WaitingGateway extends MarineUnifiedMultiBearerGateway
{
    parameters:
        @class(MarineWaitingGateway);
        string waitPolicy @enum("existing","coast","bounded","adaptive") = default("existing");
        int attemptAllowance @unit(mJ) = default(18000mJ);
        double waitLimit @unit(s) = default(11s);
        double shortWait @unit(s) = default(3s);
        double memoryInterval @unit(s) = default(12s);
        string choiceFile;
}
