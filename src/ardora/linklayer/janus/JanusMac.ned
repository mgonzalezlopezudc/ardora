// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.linklayer.janus;

import inet.common.SimpleModule;

// Half-duplex JANUS access with fixed or adaptive in-band background estimation.
simple JanusMac extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio"); // Path to the radio used for channel observations.
        double backgroundPower @unit(W) = default(1pW); // Fixed in-band background estimate for carrier sensing. Match it to the scenario's acoustic noise.
        string backgroundEstimationMode @enum("fixed","adaptive") = default("fixed"); // Use configured background power or adapt it from successive channel observations.
        bool honorEmissionControl = default(false); // Apply 013-00 source-level reductions to permitted transmissions in the requested band.
        bool enableAnnexD = default(false); // Validate and transport published application cargo.
        bool transmitLegacy = default(false); // Permit version 3 transmissions.
        bool acceptLegacy = default(false); // Accept CRC-valid v3 baselines and local v3 generic chat extension using Annex E.
        bool enableV3RawCargo = default(false); // Class 016-00 raw cargo; requires the corresponding legacy switch and reference-v3 radio framing.
        bool transmitOnly = default(false); // Keep energy sensing, suppress decoding and schedule learning.
        bool enableChatCargo = default(false); // Band A, Annex D 011-02 with unencrypted 8-bit text.
        bool singleRepeatService = default(false); // Baseline repeat service; each frame announces at most one next occurrence.
        bool reservationWakeTones = default(false); // ANEP-87 A v2 §2.1.5 optional three-tone prefix for reservations.
        bool experimentWakeReceiver = default(false); // Receive-only decoder duty cycling with a low-power marker detector. The underlying radio listens continuously.
        string wakeDetectorMode @enum("marker","tones") = default("marker"); // Private marker compatibility, or physical three-tone detector.
        double wakeToneMinPower @unit(W) = default(0W); // Minimum received power of each complete tone; synthetic detector threshold.
        double wakeProbability = default(1); // Detection probability conditional on receiving a valid private marker or qualifying three-tone sequence.
        double awakeDuration @unit(s) = default(7s); // Hold the decoder awake for this long from each detection.
        double falseWakeTime @unit(s) = default(-1s); // Inject one spurious detector event. -1 s disables it.
        double detectorPower @unit(W) = default(1mW); // Synthetic total receiver power during decoder sleep.
        double awakePower @unit(W) = default(100mW); // Synthetic total receiver power while decoding.
        double decoderStartup @unit(s) = default(0s); // Time from cold detection until a whole frame can be decoded.
        double startupPower @unit(W) = default(100mW); // Total receiver power during decoder startup.
        string decoderBatteryModule = default(""); // Optional EP battery used by the decoder load. Empty assumes unlimited energy.
        @class(::inet::janus::JanusMac);
        @display("i=ardora/block/tdma_mac");
        @signal[channelPower](type=double); // Average in-band noise and interference power in watts for an observation window.
        @signal[energyBusy](type=bool); // Whether the measured power exceeded the sensing threshold.
        @signal[accessBusy](type=bool); // Whether energy detection or an overlapping occupancy interval blocked access.
        @signal[backgroundEstimate](type=double); // Adaptive estimate of linear background power in watts.
        @signal[packetDropped](type=inet::Packet); // Packet discarded by the JANUS access procedure.
        @signal[singleRepeatOutcome](type=long); // Repeat result code in order from zero for sent, emergency, unavailable, busy or missing.
        @signal[experimentWake](type=long); // Detector outcome, 0 missed, 1 detected, 2 spurious.
        @signal[decoderPower](type=double); // Total receiver demand in watts, including detector and startup.
        @statistic[experimentWake](record=vector?);
        @statistic[channelPower](source=channelPower; unit=W; record=vector,mean); // Average in-band noise and interference power in watts for an observation window.
        @statistic[energyBusy](source=energyBusy; record=vector,sum); // Whether the measured power exceeded the sensing threshold.
        @statistic[accessBusy](source=accessBusy; record=vector,sum); // Whether energy detection or an overlapping occupancy interval blocked access.
        @statistic[backgroundEstimate](source=backgroundEstimate; unit=W; record=vector?); // Adaptive estimate of linear background power in watts.
        @statistic[packetDropped](source=packetDropped; record=count); // Packet discarded by the JANUS access procedure.
    gates:
        input packetIn @labels(pull); // Logical JANUS messages for transmission.
        output packetOut; // Decoded JANUS messages for the receiving application.
        input radioIn; // Incoming packets from the radio.
        output radioOut; // Packets submitted for radio transmission.
}
