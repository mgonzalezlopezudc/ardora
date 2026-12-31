// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.vdes.asm;

import inet.common.SimpleModule;

// Schedules application-specific messages on the enabled ASM channels. Shore stations
// can advertise fixed reservations. Other stations combine the observed reservations
// with local equipment commitments when choosing slots.
//
simple AsmMac extends SimpleModule
{
    parameters:
        string aisRelayModule = default(""); // Reporting module whose eligible AIS receptions are repeated. Empty disables repetition.
        @signal[encapsulatedVdm](type=string); // Immediate AIVDM output, using A/B for the two ASM receive channels.
        bool preferObservedChannel = default(false); // Start addressed access on the only channel heard from the peer in the last minute.
        bool carrierSense = default(false); // Sense before autonomous terrestrial broadcasts (Messages 0 and 2). The delayed Link 1 burst requires two available slots.
        @signal[carrierBusy](type=long); // Zero-based ASM channel on which the sensing window blocked a candidate.
        int sourceId; // Transmitting station identity carried by ASM messages.
        int utcEpochSeconds = default(0); // Unix seconds at simulation time zero. Use a common value across stations.
        string radioPortModule; // Path to the service's transmitter and receiver assembly.
        string transmissionCoordinatorModule = default(""); // Path to the station coordinator that arbitrates shared radio equipment.
        string reportingModule = default(""); // Path to the local IAisMotionProvider, normally AisReporting.
        double maximumArrivalMargin @unit(s) = default(1ms); // Allowance for propagation and reception timing beyond a scheduled transmission.
        bool asm1Enabled = default(true); // Allow use of the first ASM channel.
        bool asm2Enabled = default(true); // Allow use of the second ASM channel.
        bool shore = default(false); // Enable shore-station behavior for fixed allocations.
        xml fixedSchedule = default(xml("<schedule/>")); // Schedule XML with block entries and an optional shore advertisement.
        int periodicIntervalSlots = default(0); // Spacing of periodic opportunities in slots. Zero disables periodic access.
        double transmitPower @unit(W) = default(12.5W); // RF power requested for outgoing frames.
        @class(vdes::asm_::AsmMac);
        @display("i=ardora/block/tdma_mac");
    gates:
        input appIn; // Local application binding and transmission requests.
        output appOut; // Return service results and incoming application data.
        input receiveIn[2]; // Paths from the ASM 1 and ASM 2 radios, respectively. Also used for occupancy sensing.
        output transmitOut; // Encoded ASM frames for the transmitter.
}
