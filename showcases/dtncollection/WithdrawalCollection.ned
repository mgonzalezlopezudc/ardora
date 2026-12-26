// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.dtncollection;

// Keep both relay links. The sensor can also reach shore at a later
// contact on its second PPP interface.
network WithdrawalCollection extends InterruptedCollection
{
    parameters:
        // These network-wide counts retain the exact event times across both paths.
        @statistic[submissions](source=count(bundleSubmitted); record=vector; interpolationmode=sample-hold);
        @statistic[arrivals](source=count(bundleReceived); record=vector; interpolationmode=sample-hold);
        @figure[backupLabel](type=text; pos=317,227; anchor=n; text="Direct backup"; color=#0e455f; zIndex=-1);
    connections:
        sensor.pppg++ <--> { datarate = 1Mbps; delay = 1ms; @display("m=s;ls=#087770,2,dashed"); } <--> receiver.pppg++;
}
