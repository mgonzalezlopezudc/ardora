// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryviiimac;

import inet.applications.contract.IApp;

// Reliable readings over one-hop acoustic UDP; distance mode adds a reservation exchange.
simple ReadingService like IApp
{
    parameters:
        int nodeId;
        bool sink = default(false);
        bool distance = default(false);
        string destination = default("sink");
        int localPort = default(5981);
        double firstOffer @unit(s) = default(1s);
        double interval @unit(s) = default(8s);
        int offerCount = default(3);
        int queueCapacity = default(8);
        int maxAttempts = default(4);
        double timeout @unit(s) = default(3s);
        double maxPropagation @unit(s) = default(100ms);
        double minHandshake @unit(s) = default(160ms);
        double interferenceMargin @unit(s) = default(10ms);
        double controlAirtime @unit(s) = default(332.5ms); // Includes UDP, IPv4, MAC, radio header and preamble.
        double backoff @unit(s) = default(2s);
        bool deferOverheard = default(true); // Disable only in the hidden-terminal control.
        bool dropFirstCts = default(false); // Test loss at the sender only.
        bool dropAllAck = default(false); // Exhaustion control at the sender only.
        bool dropFirstAck = default(false); // Test loss at the sender only.
        @class(ObservatoryViiiMacReadingService);
        @signal[readingDelay](type=simtime_t);
        @signal[receiptDelay](type=simtime_t);
        @statistic[receiptDelay](record=count,mean,max,vector; unit=s);
        @statistic[readingDelay](record=count,mean,max,vector; unit=s);
    gates:
        input socketIn;
        output socketOut;
}
