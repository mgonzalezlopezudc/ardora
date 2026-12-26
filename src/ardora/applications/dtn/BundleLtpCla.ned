// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.dtn;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// A single unfragmented BPv7 bundle as one all-red LTP block over UDP.
// Both peers know the interval during which the bidirectional link is unavailable.
simple BundleLtpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule;
        string peerAddress;
        int port = default(1113);
        int originator = default(1); // Sending LTP engine ID, identical at both ends.
        bool sender = default(false);
        double startTime @unit(s) = default(2s); // Offer one retained bundle at this contact.
        double timeout @unit(s) = default(1s); // Eligible waiting time for a checkpoint or report.
        double nominalReportDelay @unit(s) = default(101ms); // One-way propagation plus processing and serialization.
        int maxRetries = default(2);
        double gapStart @unit(s) = default(0s);
        double gapEnd @unit(s) = default(0s);
        bool loseFirstReport = default(false); // Suppress first report to test checkpoint recovery.
        bool loseFirstAck = default(false); // Suppress first acknowledgment to test report replay.
        @class(BundleLtpCla);
        @display("i=ardora/block/dtn_cla");
    gates:
        input socketIn;
        output socketOut;
        output bundleOut;
}
