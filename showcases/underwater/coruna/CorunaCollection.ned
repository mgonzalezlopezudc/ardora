// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.underwater.coruna;

import inet.environment.common.PhysicalEnvironment;
import inet.node.inet.StandardHost;

// The two instruments share one listening modem and one shipboard VDE queue.
network CorunaCollection extends CorunaTelemetry
{
    parameters:
        @statistic[wallHits](source=count(obstaclePenetrated); record=vector; interpolationmode=none);
        @statistic[waiting](source=ship.terApp.queueLength; record=vector; interpolationmode=none);
        @statistic[quality](source=minimumSnir(modem.wlan[0].radio.packetSentToUpper); record=vector; interpolationmode=none);
        @display("bgb=1120,915,#d9f4e3");
    submodules:
        physicalEnvironment: PhysicalEnvironment {
            @display("p=610,866;is=s");
        }
        epco: StandardHost {
            @display("i=ardora/detailed/sensor");
        }
}
