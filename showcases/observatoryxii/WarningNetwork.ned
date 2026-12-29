// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryxii;

import ardora.showcases.contactstudy.ContactStudy;
import inet.node.inet.StandardHost;

// The inherited relay represents the AUV. Each sensor has its own modem.
network WarningNetwork extends ContactStudy
{
    submodules:
        neighbour[2]: StandardHost {
            @display("p=95,385,row,60;i=ardora/detailed/sensor");
        }
}
