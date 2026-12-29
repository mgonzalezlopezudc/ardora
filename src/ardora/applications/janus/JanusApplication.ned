// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.janus;

import inet.common.SimpleModule;

// Generates and receives logical baseline messages on the JANUS MAC.
simple JanusApplication extends SimpleModule
{
    parameters:
        int classUserId = default(1); // Eight-bit JANUS class user identifier.
        int applicationType = default(0); // Six-bit application code within the selected class.
        int applicationData = default(0); // Unsigned 34-bit baseline application field before any scheduled repeat encoding.
        string environmentalRole @enum("off","requester","station") = default("off"); // Band A, v4 008-50. Requester replaces the three generic baseline fields. Station responds only when environmentalResponseEnabled is set.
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
        bool environmentalResponseEnabled = default(false); // Private ARDORA-ENV1 response over Generic Text Chat, not an ANEP-87 environmental response format.
        double bathyDepth @unit(m) = default(0m); // Depth of the configured temperature observation.
        double bathyTemperature = default(0); // Configured temperature observation in degrees Celsius.
        double veloDepth @unit(m) = default(0m); // Depth of the configured sound-speed observation.
        double veloSpeed @unit(mps) = default(1500mps); // Configured sound-speed observation.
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
