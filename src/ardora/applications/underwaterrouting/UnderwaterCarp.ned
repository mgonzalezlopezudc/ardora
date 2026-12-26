// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.underwaterrouting;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Single-source CARP research profile for short acoustic trials. Each node has a
// fixed distance in hops from the sink. Only closer peers answer PING. Supply
// different reply delays for relays sharing a channel. Each train holds one record.
//
simple UnderwaterCarp extends SimpleModule like IApp
{
    parameters:
        string interfaceTableModule = default("^.interfaceTable"); // IPv4 host interface table.
        string acousticInterface = default("wlan0"); // Interface for the acoustic hop.
        int hops; // Zero denotes the sink. Positive values are preconfigured ranks.
        int port = default(5555); // Common UDP port for a single acoustic IPv4 interface.
        int recordCount = default(0); // Set on one source only.
        string payload = default("water"); // Application data, 1 to 200 bytes on the 256 B MTU.
        double startTime @unit(s) = default(1s); // First observation.
        double sendInterval @unit(s) = default(5s); // Time between offered records.
        double maxAge @unit(s) = default(5s); // Exclusive lifetime, shared by every node.
        double turnaround @unit(s) = default(0.1s); // Reserve time after submitting ACK before the next PING.
        double replyDelay @unit(s) = default(0.05s); // Offset from receiving PING to sending PONG.
        double replyWindow @unit(s) = default(0.6s); // Collection interval from sending PING.
        double ackTimeout @unit(s) = default(0.5s); // From submitting one DATA to accepting its ACK.
        double alpha = default(0.5); // Weight of the newest DATA/ACK result.
        double stopOperationTimeout @unit(s) = default(2s); // Grace period for closing the UDP socket.
        @class(UnderwaterCarp);
        @display("i=ardora/block/underwater_routing");
        @lifecycleSupport;
        @signal[packetSent](type=inet::Packet);
        @signal[packetReceived](type=inet::Packet);
        @signal[selectedPeer](type=unsigned long); // Next hop IPv4 address as an unsigned integer.
        @signal[deliveredSequence](type=unsigned long); // Unique record delivered at the sink.
        @statistic[selectedPeer](record=vector; interpolationmode=none);
        @statistic[deliveredSequence](record=vector; interpolationmode=none);
        @signal[deliveryAge](type=simtime_t);
        @statistic[deliveryAge](source=deliveryAge; unit=s; record=stats,vector);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
