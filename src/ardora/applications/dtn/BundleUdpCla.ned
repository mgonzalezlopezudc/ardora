//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package ardora.applications.dtn;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends one serialized bundle per UDP datagram during eligible contacts. Static routes
// map endpoints to peer indices. Scheduled routing instead uses the contact plan and
// canonical peer node identifiers. The bundle and UDP/IP headers must fit the peer path
// MTU.
//
simple BundleUdpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule; // Path to the local bundle protocol agent holding the records to forward.
        string localAddress = default(""); // Local address for the UDP socket.
        int localPort; // Local UDP port to bind.
        string peers = default(""); // Space-separated IPv4 address, port and path MTU triples.
        string routes = default(""); // Space-separated destination EID and zero-based peer index pairs.
        bool blindReplication = default(false); // Consider all configured outgoing peers for each remote bundle.
        int sprayCopies = default(0); // Positive enables the private credit service on this port.
        string sprayPeerNodes = default(""); // BP node EIDs in configured peer order.
        int sprayLedgerCapacity = default(64); // Each of the outgoing and incoming ledgers.
        int sprayAttempts = default(2); // Total submissions per offer, paced like other data.
        string contacts = default(""); // Space-separated peer index, opening and closing decimal seconds triples.
        bool scheduledRouting = default(false); // Use the contact-plan research routing profile.
        string withdrawnContacts @mutable = default(""); // Local view of unavailable plan IDs, separated by spaces. Replace the list to restore contacts.
        bool recoverWithdrawnRoute = default(false); // Allow one alternate source handoff if an onward contact is withdrawn before opening.
        int contactPlanVersion = default(1); // Format version of the scheduled contact plan.
        string contactPlanFile = default(""); // CSV file of directed contacts with opening and closing times, bit rates and one-way delays.
        string scheduledPeerNodes = default(""); // Canonical node IDs in peer order.
        string pacingSeconds = default("1"); // Minimum submission spacing expressed as decimal seconds.
        int maxBundleBytes @unit(B) = default(65507B); // Maximum serialized bundle size before adding IPv4 and UDP headers.
        @class(BundleUdpCla);
        @display("i=ardora/block/dtn_cla");
        @lifecycleSupport;
        @signal[bundleSubmitted](type=inet::Packet); // One serialized bundle handed to UDP, before any remote delivery is known.
        @signal[bundleReceived](type=inet::Packet); // Incoming bundle traffic observed at the UDP convergence layer.
    gates:
        input socketIn; // Incoming UDP data and service indications.
        output socketOut; // Data and control requests to the UDP service.
        output bundleOut; // Complete serialized datagrams passed to the local bundle agent.
}
