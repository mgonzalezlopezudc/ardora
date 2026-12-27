// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.networklayer.oceanrouting;

// Native packet service for UWAN or the group-capable R-MAC profile.
// Advertisements, data, receipt feedback and time all share one interface.
simple NativeOceanRouting
{
    parameters:
        int nodeId; // Unique 32-bit identity.
        int epoch @mutable = default(1); // Increase before reusing a sequence.
        bool sink = default(false); // Deliver matching payloads here.
        string policy @enum("vapr","eedbr") = default("vapr"); // Network forwarding rule.
        double depth @mutable @unit(m); // Local pressure observation, positive down.
        double energyFraction @mutable = default(1); // Local residual/initial estimate.
        double beaconInterval @unit(s) = default(6s); // Advertisement period.
        double firstBeacon @unit(s) = default(1s); // Initial advertisement.
        double neighborLifetime @unit(s) = default(18s); // Maximum observation age.
        double routeLifetime @unit(s) = default(40s); // Lifetime from sink emission.
        double packetLifetime @unit(s) = default(120s); // Lifetime from submission.
        double duplicateLifetime @unit(s) = default(120s); // Per-hop duplicate state.
        double holdSlot @unit(s) = default(1s); // Secondary candidate hold unit.
        double receptionProbability = default(0.9); // VAPR expected progress parameter.
        int maxHops = default(8); // Maximum data and feedback hops.
        int maxCandidates = default(32); // Reserve MTU space for this many IDs.
        int maxPayload @unit(B) = default(80B); // Worst case includes 32 candidates.
        int windowSize = default(16); // Offers per feedback window.
        int referenceId = default(0); // Zero disables clock discovery.
        double firstProbe @unit(s) = default(2s); // First reference sample.
        double probeSpacing @unit(s) = default(4s); // Separation between probes.
        double clockLifetime @unit(s) = default(38s); // Holdover from fit receipt.
        double residualLimit @unit(s) = default(50us); // Maximum fit residual.
        @class(NativeOceanRouting);
        @display("i=block/routing");
    gates:
        input groupIn @allowUnconnected; // Send raw one-hop service bytes.
        output groupOut @allowUnconnected; // Native source ID (uint32 big endian), then bytes.
        input payloadIn @allowUnconnected;
        output payloadOut @allowUnconnected;
        input ifIn;
        output ifOut;
}
