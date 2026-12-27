// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceantransfer;

import ardora.applications.underwater.UnderwaterProbeApp;
import inet.applications.udpapp.UdpBasicApp;

// One object per application start. Use distinct UDP ports for data, replies and probes.
// List optical, acoustic and induction peers as in UnderwaterProbeApp.
simple OceanTransferSender extends UnderwaterProbeApp
{
    parameters:
        int sourceId; // Nonzero 32-bit source identity
        int firstObjectId = default(1); // Nonnegative, increments on restart
        string objectPayload; // 1 to 65536 bytes
        int windowSize = default(1); // 1 to 4 segments per burst
        int retryLimit = default(3); // 0 to 100 additional attempts per segment
        bool loseFirstReply = default(false); // Test loss after the reverse packet arrives
        double maximumAge @unit(s); // Positive, exclusive age limit
        double retryTimeout @unit(s); // From first transmission, longer than the burst
        double burstGap @unit(s); // Positive wait after progress before probing again
        bool acousticOnly = default(false); // Skip probing, use the second address
        bool restartOnChange = default(false); // Discard progress on bearer change for comparison
        messageLength = default(0B);
        @class(OceanTransferSender);
        @signal[segmentSent](type=long);
        @statistic[segmentSent](record=vector);
        @signal[progress](type=long);
        @statistic[progress](record=vector);
}

// Reply on the return path after a burst. Terminal entries count toward the capacity limit.
simple OceanTransferReceiver extends UdpBasicApp
{
    parameters:
        double maximumAge @unit(s); // Same positive age limit as sender
        double replyIdle @unit(s); // Positive, larger than the maximum within-burst gap
        int capacity = default(4); // 1 to 4 objects, at most 65536 bytes each
        int dropFirst = default(-1); // Test loss of the first copy of this index (-1 disables)
        bool dropFirstBurst = default(false); // Test loss of every frame through firstBurstEnd
        double firstBurstEnd @unit(s) = default(0s); // Absolute cutoff, exclusive
        startTime = default(0s);
        sendInterval = default(0s);
        messageLength = default(0B);
        destAddresses = "";
        @class(OceanTransferReceiver);
        @signal[objectReceived](type=inet::Packet);
        @statistic[objectReceived](record=count,vector(packetBytes));
        @signal[deliveredOctet](type=long);
        @statistic[deliveredOctet](record=vector?);
        @signal[replyStatus](type=long);
        @statistic[replyStatus](record=vector);
        @signal[segmentReceived](type=long);
        @statistic[segmentReceived](record=vector);
}
