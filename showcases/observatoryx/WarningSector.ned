// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.observatoryx;

simple SectorTraffic
{
    parameters:
        string workload;
    gates:
        output uplink[64];
}

simple WarningGateway
{
    gates:
        input uplink[64];
        output backhaul;
}

simple WarningStation
{
    parameters:
        string trace;
    gates:
        input backhaul;
}

// The sector source schedules one independent uplink per site. The gateway
// admits packets in reception order before any backhaul delay is applied.
network WarningSector
{
    parameters:
        int allowanceUJ;
        int capacity;
    submodules:
        sector: SectorTraffic {
            @display("p=100,200;i=ardora/detailed/sensor");
        }
        gateway: WarningGateway {
            @display("p=280,75;i=ardora/detailed/buoy");
        }
        shore: WarningStation {
            @display("p=460,75;i=ardora/detailed/coaststation");
        }
    connections:
        for i=0..63 {
            sector.uplink[i] --> ned.DatarateChannel { datarate = 16bps; } --> gateway.uplink[i];
        }
        gateway.backhaul --> ned.DelayChannel { delay = 240s; } --> shore.backhaul;
}
