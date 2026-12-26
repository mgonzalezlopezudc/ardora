// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.dtn;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Each unfragmented BPv7 bundle gets its own all-red LTP session over UDP.
// Both peers know the interval during which the bidirectional link is unavailable.
simple BundleLtpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule;
        string peerAddress;
        int port = default(1113);
        int originator = default(1); // Sending LTP engine ID, identical at both ends.
        bool sender = default(false);
        double startTime @unit(s) = default(2s); // Offer the current forwarding records once.
        double timeout @unit(s) = default(1s); // Eligible waiting time for a checkpoint or report.
        double nominalReportDelay @unit(s) = default(101ms); // One-way propagation plus processing and serialization.
        int segmentBytes = default(1400); // Client bytes per UDP segment, 1..1400.
        int maxSessions = default(16); // Bound on distinct session identities per run.
        int maxRepairs = default(4); // Selective repair cycles per block.
        xml outages = default(xml("<outages/>")); // Ordered gaps replace gapStart and gapEnd.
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
