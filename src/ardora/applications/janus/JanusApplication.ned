// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.janus;

import inet.common.SimpleModule;

// Generates and receives logical baseline messages on the JANUS MAC.
simple JanusApplication extends SimpleModule
{
    parameters:
        int packetVersion = default(4); // Baseline packet version 3 or 4; v3 generic chat is a local compatibility extension.
        int classUserId = default(1); // Eight-bit JANUS class user identifier.
        int applicationType = default(0); // Six-bit application code within the selected class.
        int applicationData = default(0); // Unsigned 34-bit baseline application field before any scheduled repeat encoding.
        string annexRole @enum("off","sender","peer") = default("off"); // Dedicated Annex D endpoint. Sender submits once by default.
        string annexFields = default(""); // Space-separated field=integer pairs in wire units.
        string annexOpaqueHex = default(""); // Externally encoded chat body before the CRC.
        int annexReservation = default(-1); // Automatic for cargo, explicit Annex B index for 013-00.
        string annexChatMessages = default(""); // Optional | separated acknowledged chat messages, sent at sendInterval.
        bool annexCumulativeAck = default(false); // Peer acknowledges a contiguous sequence from annexChatStartId.
        int annexChatStartId = default(0); // First expected message ID for cumulative ACK, 0..31.
        bool annexForwarding = default(false); // Advertised forwarding capability.
        bool annexRespond = default(false); // Enable automatic responses on a peer.
        string annexReplyFields = default(""); // Local response values, including SALSA address and masks.
        int salsaExpectedNeighbours = default(1); // Responses required before joining; busy responses also require a neighbour mask.
        double salsaResponseDelay @unit(s) = default(0s); // Peer delay after receiving a first-contact request.
        @signal[annexReceived](type=inet::Packet);
        @signal[underwaterAisPosition](type=inet::Packet); // Projected Class A fields for a valid underwater contact.
        @statistic[underwaterAisPosition](source=underwaterAisPosition; record=count);
        @signal[annexFieldsReceived](type=string);
        @signal[annexAcknowledged](type=long); // 1 ACK or 0 NACK per resolved message.
        @signal[annexJoined](type=long); // Selected SALSA address.
        @signal[requestedPhyReceived](type=long); // Table XXVI raw modem selector.
        @statistic[annexReceived](record=count);
        @statistic[annexAcknowledged](record=vector);
        @statistic[annexJoined](record=vector);
        string environmentalRole @enum("off","requester","station") = default("off"); // Band A, v4 008-50. Requester replaces the three generic baseline fields. Station responds only when environmentalResponseEnabled is set.
        bool environmentalModemEnabled = default(false); // Select preconfigured secondary receivers on supported 008-50 requests.
        string environmentalBandCRadio = default(""); // Module path to a dedicated Band C radio initially off.
        string environmentalBandERadio = default(""); // Module path to a dedicated Band E radio initially off.
        @signal[environmentalModemSelection](type=long); // 12 or 13 when selected, -1 if unavailable or unsupported.
        @statistic[environmentalModemSelection](record=vector);
        bool requestBathy = default(false); // Select bathythermal observations (bit 29).
        bool requestVelo = default(false); // Select sound velocity profile (bit 32).
        int requestedPhy = default(0); // Table XXVI raw code 0..15. No change to baseline modulation.
        int soundVelocityCode = default(255); // Table XXV raw 0..255, 255 denotes at least 1548 m/s.
        int requestTimeCode = default(1023); // Raw 0..1023, 1023 denotes empty.
        int channelModelCode = default(0); // Table XXVII raw 0..3.
        @signal[environmentalSelection](type=long); // Accepted flags, BATHY=8, VELO=1.
        @signal[unsupportedSelection](type=long); // Raw ten-bit flags of a valid request outside this profile.
        @statistic[environmentalSelection](record=count,vector);
        @statistic[unsupportedSelection](record=count,vector);
        bool environmentalResponseEnabled = default(false); // Enable private ARDORA-ENV1 responses on an environmental station or responding Annex peer. This is not an ANEP-87 environmental response format.
        double bathyDepth @unit(m) = default(0m); // Depth of the configured temperature observation.
        double bathyTemperature = default(0); // Configured temperature observation in degrees Celsius.
        double veloDepth @unit(m) = default(0m); // Depth of the configured sound-speed observation.
        double veloSpeed @unit(mps) = default(1500mps); // Configured sound-speed observation.
        // Private one-message stop-and-wait experiment. Configure the same route
        // and transaction ID at all participants, with distinct chatStationId values.
        bool reliableChat = default(false);
        int reliableSource = default(0);
        int reliableDestination = default(1);
        int reliableRelay = default(-1); // -1 selects direct delivery.
        int reliableId = default(0); // 16-bit transaction ID.
        int reliableRetries = default(2); // Additional submissions after timeout.
        double reliableTimeout @unit(s) = default(60s); // From application submission, including channel access.
        @signal[reliableAttempt](type=long); // One-based submission count.
        @signal[reliableResult](type=long); // 1 acknowledged, 0 exhausted.
        @statistic[reliableAttempt](record=count,vector);
        @statistic[reliableResult](record=vector);
        string v3RawCargoHex = default(""); // Nonempty hexadecimal class 016-00 raw cargo, sent at each interval; requires v3 and MAC enableV3RawCargo and transmitLegacy.
        @signal[v3RawCargoReceived](type=inet::Packet); // Validated full v3 class 016-00 packet, including its baseline.
        @statistic[v3RawCargoReceived](record=count);
        bool sendChat = default(false); // Send 011-02 unencrypted 8-bit ASCII text at each send interval.
        string chatText = default("");
        int chatStationId = default(0); // Sender identifier, 0..254.
        int chatDestinationId = default(255); // Destination identifier, 0..255; 255 broadcasts.
        @signal[chatReceived](type=string); // Addressed, validated Generic Text Chat text.
        @signal[environmentalResponse](type=long); // Flags of a parsed private response.
        @signal[bathyDepthReceived](type=double);
        @signal[bathyTemperatureReceived](type=double);
        @signal[veloDepthReceived](type=double);
        @signal[veloSpeedReceived](type=double);
        @statistic[environmentalResponse](record=count,vector);
        bool mobilityFlag = default(false); // Set the baseline header flag identifying a mobile transmitter.
        bool announceSingleRepeat = default(false); // Queue a scheduled sequence at startTime. Requires singleRepeatService in the MAC.
        int repeatIntervalIndex = default(2); // Packet version 4 Annex C repeat index.
        int repeatCount = default(1); // Number of follow-ups; each except the last announces the next.
        string experimentRole @enum("off","sender","sink") = default("off"); // Private one-shot multi-frame exchange. The sender uses applicationData as a unique 16-bit transaction ID.
        bool sendWakeMarker = default(true); // Precede the announcement with a separate baseline in the private experiment.
        int experimentCargo = default(-1); // Unsigned two-byte follow-up value, or -1 to send only the announcement after the optional wake marker.
        double startTime @unit(s) = default(0s); // Simulation time for the first submission.
        double sendInterval @unit(s) = default(5s); // Time between successive application submissions.
        @class(::inet::janus::JanusApplication);
        @display("i=ardora/block/telemetry_source");
        @signal[baselineReceived](type=inet::Packet); // Baseline JANUS packet presented to the application.
        @signal[experimentAnnouncement](type=long); // Transaction identifier in a received private announcement.
        @signal[experimentDelivery](type=long); // Value delivered within the announced reservation.
        @statistic[experimentAnnouncement](record=count?,vector?);
        @statistic[experimentDelivery](record=count?,vector?);
        @statistic[baselineReceived](source=baselineReceived; record=count); // Baseline JANUS packet presented to the application.
    gates:
        input in; // Received JANUS messages from the MAC.
        output out @labels(push); // Generated baseline messages queued for channel access.
}
