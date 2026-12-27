// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.networklayer.oceanrouting;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Opportunistic underwater routing overlay. See showcases/oceanrouting/README.md.
simple OceanRouting extends SimpleModule like IApp
{
    parameters:
        int nodeId;
        string policy = default("vapr"); // vapr, eedbr, or dbr
        bool sink = default(false);
        bool origin = default(false);
        double depthOffset @unit(m) = default(0m); // depth = offset - mobility z
        double beaconInterval @unit(s) = default(4s);
        double beaconSlot @unit(s) = default(100ms);
        double neighborLifetime @unit(s) = default(12s);
        double routeLifetime @unit(s) = default(24s);
        double trafficStart @unit(s) = default(30s);
        double trafficInterval @unit(s) = default(10s);
        int trafficCount = default(1);
        double duplicateDelay @unit(s) = default(0s); // zero disables duplicate injection
        double clusterRange @unit(m) = default(120m);
        double candidateReceptionProbability = default(0.8);
        int dropSinkSequence = default(0); // deterministic loss control; zero disables
        double feedbackSlot @unit(s) = default(200ms);
        double deliveryThreshold = default(0.9);
        double holdSlot @unit(s) = default(1s);
        double seenLifetime @unit(s) = default(120s);
        int maxSeen = default(1024);
        int maxHops = default(16);
        @class(OceanRouting);
        @lifecycleSupport;
    gates:
        input payloadIn @directIn; // Byte packet submitted with sendDirect.
        output payloadOut @loose; // Unique sink deliveries.
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
