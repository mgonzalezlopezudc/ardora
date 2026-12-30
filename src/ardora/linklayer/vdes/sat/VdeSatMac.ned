// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.vdes.sat;

import inet.common.SimpleModule;

// Models satellite and vessel access to satellite VDE. The satellite advertises a
// channel plan that determines access opportunities for short data and allocated
// transfers. Configure the same UTC epoch at both ends. Shared operation needs
// compatible radio ports.
//
simple VdeSatMac extends SimpleModule
{
    parameters:
        bool simplifiedTerminal = default(false); // Advertise the simplified terminal class independently of output power.
        bool satellite = default(false); // Act as the satellite when true or as a mobile station when false.
        // Optional fixed-path receiver model. Reject Type 12 when the arrival
        // offset from its nominal transmission time differs from the last
        // selected bulletin fragment by more than this tolerance. Leave at
        // zero for moving paths unless their delay variation is bounded.
        double allocationDelayTolerance @unit(s) = default(0s);
        bool enableBulletin = default(true); // Enable satellite bulletin transmission.
        bool enableSharing = default(false); // Enable use of the additional shared satellite channels.
        bool preferSharedUplink = default(false); // Prefer a shared uplink when the equipment permits access.
        // Operator-coordinated pair C exclusions, repeated every UTC minute.
        // Each <window first="..." count="..."/> starts at a zero-based slot and may cross slot 2249.
        xml terrestrialReservations = default(xml("<reservations/>"));
        string coordinatedShoreMac = default(""); // Optional ideal backhaul from a shore MAC for live upper-band grants.
        double minimumSlantRange @unit(m) = default(0m); // Positive footprint bound enables the Link 28 flux check.
        double minimumElevation @unit(deg) = default(0deg); // Lowest elevation in the protected footprint.
        bool preferSharedDownlink = default(enableSharing); // Prefer a shared downlink when available.
        // Optional operator policy for Link 28. The ceiling must cover the weakest
        // terrestrial link in the footprint. Zero means no bound is known.
        bool requireSharedDownlinkPowerLimit = default(false);
        double sharedDownlinkPowerLimit @unit(W) = default(0W);
        // Optional research policy. Require the power ceiling above and recent,
        // successful upper-band VDE-TER receptions at every listed radio.
        bool adaptiveSharedDownlink = default(false); // Select feedback by default for existing configurations.
        string downlinkPolicy = default(adaptiveSharedDownlink ? "feedback" : "fixed"); // exclusive, fixed, feedback, predictive or a registered VdeSatDownlinkPolicy class.
        // Operator backhaul. Delay and error are sampled for each surviving report.
        volatile double reportDelay @unit(s) = default(0s);
        double reportLossProbability = default(0);
        int reportRng = default(0); // Local RNG index for loss draws only.
        volatile double reportPowerErrorDb = default(0); // Signed dB bias or a random expression.
        double predictionHorizon @unit(s) = default(30s); // Look ahead from each decision.
        double predictionMarginDb = default(0); // Extra projected headroom above the floor.
        string monitoredTerrestrialRadios = default(""); // Space-separated radio paths. An empty list forces pair A.
        double minimumTerrestrialSignalPower @unit(W) = default(0W); // Operator floor at the receivers for the configured ceiling. Zero disables sharing.
        double terrestrialReportLifetime @unit(s) = default(0s); // Reports expire at this age. Zero disables sharing.
        int utcEpochSeconds = default(946684800); // Unix seconds at simulation time zero. Use a common value across stations.
        int satelliteId = default(1); // Identifier of the satellite associated with the channel plan.
        int stationId = default(1); // Local station identifier used in VDE exchanges.
        int primaryNetworkId = default(1); // Primary network identity used for satellite access.
        int roamingNetworkId = default(0); // Additional network identity used when roaming.
        int maximumUplinkKilobytes = default(64); // Uplink data allowance expressed in kilobytes.
        string radioPortModule; // Path to the service's transmitter and receiver assembly.
        string transmissionCoordinatorModule = default(""); // Path to the station coordinator that arbitrates shared radio equipment.
        xml bulletins = default(xml("<bulletins><board version='1' start='0' lifetime='10' advertiseAt='0'/></bulletins>")); // XML schedule of bulletin versions, validity intervals and advertisement times.
        xml accessControls = default(xml("<controls/>")); // XML schedule of satellite access control changes.
        double transmitPower @unit(W) = default(12.5W); // RF power requested for outgoing frames.
        @class(vdes::sat::VdeSatMac);
        @signal[downlinkDecision](type=string); // Reason, with VdeSatDownlinkDecision details.
        @signal[downlinkSharingPermitted](type=bool); // Each permission check, including retries.
        @signal[terrestrialReport](type=string); // observed, lost, received or reordered, with VdeSatReport details.
        @signal[feedbackAge](type=simtime_t); // Oldest latest observation at a decision, absent if any monitor is silent.
        @signal[feedbackConfidence](type=double); // Smallest remaining fraction of report lifetime, zero for missing or stale reports.
        @signal[sharedBurstDuration](type=simtime_t); // Airtime of an admitted Link 28 burst.
        @signal[exclusiveBurstDuration](type=simtime_t); // Airtime of an admitted Link 25 burst.
        @statistic[downlinkSharingPermitted](record=count,mean,vector);
        @statistic[feedbackAge](unit=s; record=mean,max,vector);
        @statistic[feedbackConfidence](record=mean,vector);
        @statistic[sharedBurstDuration](unit=s; record=count,sum,vector);
        @statistic[exclusiveBurstDuration](unit=s; record=count,sum,vector);
        @signal[serviceInterrupted](type=long); // Number of service requests interrupted by the satellite MAC.
        @signal[satelliteHandover](type=long); // Satellite identifier adopted when a mobile station acquires or hands over to a satellite pass.
        @signal[activeSatelliteId](type=long); // Currently active satellite identifier (0 when no satellite bulletin is active).
        @statistic[interruptedRequests](source=serviceInterrupted; record=sum); // Interrupted satellite service requests summed across interruption events.
        @statistic[satelliteHandovers](source=count(satelliteHandover); record=last); // Total satellite acquisitions and pass handovers observed by the mobile station.
        @statistic[activeSatelliteId](record=vector); // Timeline of active satellite identifiers.
        @display("i=ardora/block/tdma_mac");
    gates:
        input appIn; // Local application binding and transmission requests.
        output appOut; // Return service results and incoming application data.
        input scriptedIn; // Inject transmissions from a scenario driver.
        input radioIn; // Incoming packets from the radio.
        input sharedRadioIn; // Frames received on the shared satellite band.
        output radioOut; // Packets submitted for radio transmission.
        output rawOut; // Received satellite traffic for external observation.
}
