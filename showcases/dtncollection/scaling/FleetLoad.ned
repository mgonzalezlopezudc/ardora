// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.dtncollection.scaling;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

// Each active vessel queues a burst for a distinct shore contact.
// Idle pairs isolate topology size from the number of transfers.
network FleetLoad
{
    parameters:
        int vessels;
        int active;
    types:
        channel Contact extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        vessel[vessels]: StandardHost {
            numApps = index < parent.active ? 1 : 0;
        }
        shore[vessels]: StandardHost {
            numApps = index < parent.active ? 1 : 0;
        }
    connections:
        for i = 0..vessels-1 {
            vessel[i].pppg++ <--> Contact <--> shore[i].pppg++;
        }
}
