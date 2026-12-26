// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimeservices;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends complete S-124 exercise datasets over addressed terrestrial VDE segments.
// A request asks a named shore station for its current file using short data.
// The warning register survives a change of shore station.
//
// Relative input files use the directory where the parameter was assigned.
simple MaritimeSafetyApp extends SimpleModule like IApp
{
    parameters:
        xml schedule = default(xml("<service/>")); // Chronological send and request elements. See showcases/maritimeservices.
        bool queryOnHandover = default(false); // Ask the new shore controller for its latest file if any warning is still active.
        bool expediteReplies = default(false); // At a terrestrial shore station, prefer requested datasets over queued routine transfers.
        string latestFile = default(""); // Reply to a request with this file. Empty disables replies.
        string area = default(""); // If supplied, use only this generalArea location name.
        double lifetime @unit(s) = default(60s); // VDE transfer lifetime from submission.
        @signal[activeWarnings](type=long); // Size of the local register after each accepted dataset.
        @statistic[activeWarnings](title="Active warnings at the receiver"; source=activeWarnings; record=max,last; interpolationmode=sample-hold);
        @class(vdes::ter::MaritimeSafetyApp);
        @display("i=ardora/block/vdes_traffic");
    gates:
        input socketIn;
        output socketOut;
}
