// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.dtn.tcpcl;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Configured TCPCLv4 peer. An active session sends retained bundles in sequence.
simple BundleTcpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule; // Path to the local bundle protocol agent holding the records to forward.
        string peerNodeId; // Expected node identifier of the remote TCPCL endpoint.
        bool active = default(false); // Initiate the connection when true, otherwise listen for a peer.
        string peerAddress = default(""); // Required in the active role.
        int port = default(4556); // TCP port used for the convergence layer session.
        bool requireTls = default(false); // Both peers must negotiate TLS when enabled.
        bool allowBundleFragments = default(false); // Allow one BPv7 fragment per transfer when the agent supports fragments.
        string tlsCaFile = default(""); // PEM trust anchors and any offline revocation lists.
        bool tlsCheckCrl = default(false); // Require current CRLs for the peer and every intermediate issuer.
        string tlsCertificateFile = default(""); // Local certificate file used when TLS is required.
        string tlsKeyFile = default(""); // Local private key file for the simulated TLS endpoint.
        double connectDelay @unit(s) = default(1s); // Relative to application startup.
        int maxConnectRetries = default(0); // Active open failures only. Wait 1, 2, 4, ... seconds, capped at 60 s.
        double sessionTimeout @unit(s) = default(10s); // Bounds negotiation and transfer.
        int keepaliveInterval = default(0); // Preferred TCPCL keepalive in whole seconds. Zero disables it.
        int minSessionKeepalive = default(0); // Minimum acceptable negotiated interval in seconds. Zero permits disabled keepalives.
        bool advertiseNodeId = default(true); // Set false to omit the local ID from cleartext SESS_INIT.
        string initialTransferId = default("0"); // Decimal count of IDs already consumed in a simulated session prefix.
        int segmentWriteSize @unit(B) = default(0B); // Maximum TCPCL segment bytes per application write. Zero submits a complete message.
        double segmentWriteInterval @unit(s) = default(0s); // Positive spacing between writes within a segment when segmentWriteSize is set.
        int maxOutboundTransfers = default(1); // Per active session, including refused transfers.
        int segmentMru @unit(B) = default(4096B); // Maximum number of bytes accepted in one incoming transfer segment.
        int transferMru @unit(B) = default(65507B); // Maximum bytes accepted across a complete incoming transfer.
        int readSize @unit(B) = default(4096B); // Requested TCP read size in bytes. A read may contain part of a protocol message.
        @class(BundleTcpCla);
        @display("i=ardora/block/dtn_cla");
        @lifecycleSupport;
    gates:
        input socketIn; // Incoming TCP data and service indications.
        output socketOut; // Data and control requests to the TCP service.
}
