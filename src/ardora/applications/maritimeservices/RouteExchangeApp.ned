// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimeservices;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Research model of route upload and application acknowledgement.
// Uses an ARDORA XML envelope and terrestrial VDE service. This does
// not implement the IEC REST, discovery or security interfaces.
//
// Relative input files use the directory where the parameter was assigned.
simple RouteExchangeApp extends SimpleModule like IApp
{
    parameters:
        int peer; // VDE station identifier of the route exchange peer.
        xml uploads = default(xml("<uploads/>")); // Chronological upload elements with at and file attributes.
        bool acknowledgeOpened = default(true); // Send an application response after parsing a route.
        double lifetime @unit(s) = default(60s); // Timeout for each VDE submission.
        @class(vdes::ter::RouteExchangeApp);
        @display("i=ardora/block/vdes_traffic");
    gates:
        input socketIn;
        output socketOut;
}
