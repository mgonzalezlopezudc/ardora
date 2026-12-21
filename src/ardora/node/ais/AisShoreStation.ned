// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.node.ais;

// Models a stationary AIS shore station with a reporting module, MAC and two receive
// channels. Configure a unique MMSI and coordinate fixed slots across shore stations.
// The tracker and application are optional.
//
module AisShoreStation extends AisStationBase
{
    parameters:
        mobility.typename = "inet.mobility.static.StationaryMobility";
        mac.profile = "shore";
        @display("i=ardora/detailed/coaststation");
}
