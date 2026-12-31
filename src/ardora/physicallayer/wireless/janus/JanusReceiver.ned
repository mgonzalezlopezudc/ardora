// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Select generic SNIR, chip energy, or real passband reception.
module JanusReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        bool sampleAutonomous = default(false); // Run a continuous detector clock independent of packet reception events.
        bool sampleCancellation = default(false); // Subtract a validated decoded waveform and retry on the residual.
        bool sampleReferenceV3 = default(false); // Decode reference v3 framing, including class 016-00 raw cargo.
        bool sampleDynamicTracking = default(false); // Estimate a smoothly varying clock from the hopped tones.
        bool sampleChatRecovery = default(false); // Check nearby end states for v4 plaintext chat cargo.
        bool sampleWeakPilot = default(false); // Retry stationary acquisition using coherent preamble evidence.
        int sampleMaxEchoes = default(1); // Maximum signed reflections for sampleSparseChannel (1 to 8).
        bool sampleWeakIntegration = default(false); // Refine phase and rate using the whole data block.
        bool sampleMotionSearch = default(false); // Search for a sinusoidal rate change after a weak decode fails.
        bool sampleSparseChannel = default(false); // Estimate sparse echoes from pilot tones.
        bool sampleCoherent = default(false); // Integrate pilot phase and combine tone pairs coherently.
        bool samplePilotValidation = default(false); // Require phase agreement and distributed pilot hits.
        bool sampleChannelTracking = default(false); // Confidence-weighted updates of the inverse channel.
        bool sampleAdaptiveDetection = default(false); // Estimate a local pilot threshold below the configured ceiling.
        bool sampleStagedSearch = default(false); // Screen a sparse time and Doppler grid before refinement.
        int sampleMaxHypotheses = default(1); // Distinct peaks per search, 1 to 8.
        int sampleCancellationPasses = default(1); // Maximum subtraction depth per candidate, 1 to 8.
        int sampleCancellationDelay = default(0); // Last fitted delay in samples, 1 to 128. Zero uses chip fits.
        double sampleDetectionThreshold = default(0.12); // Mean normalized pilot energy, 0.015 to 1.
        bool sampleDecoding = default(sampleAutonomous); // Native passband receiver for A-E and dyadic chip durations.
        bool sampleContinuous = default(sampleAutonomous); // Buffer arriving waveforms on a common receiver clock and acquire blindly.
        bool sampleBlind = default(false); // Search the entire sample buffer and infer baseline or generic chat length.
        bool sampleAdaptive = default(false); // Refresh equalizer from recent tone decisions.
        double sampleClockPpm = default(0); // Independent receiver sampling-clock error.
        string sampleChannelFile = default(""); // Time-varying FIR snapshots, time_s,delay_s,gain.
        double sampleNoiseColor = default(0);
        double sampleImpulseRate @unit(Hz) = default(0Hz);
        double sampleImpulseRms = default(0);
        double sampleGain = default(1);
        double sampleAgcTarget = default(0);
        double sampleFullScale = default(0);
        int sampleAdcBits = default(0);
        bool sampleTracking = default(true); // Update sampling rate and timing after acquisition.
        bool sampleEqualization = default(false); // Estimate a regularized inverse filter from the preamble.
        double sampleDopplerVariation = default(0); // Peak fractional rate variation over one sinusoidal cycle.
        int sampleEchoSpacing = default(120); // Delay between consecutive paths in samples.
        string sampleEchoGains = default(""); // Signed amplitude ratios for successive echoes, space separated.
        int sampleNoiseSeed = default(0); // Mixed with receiver ID and arrival time for repeatable noise.
        bool chipDecoding = default(false); // Compare per-chip energy in the active frequency slot and correct erasures.
        bool preambleAcquisition = default(false); // Detect the known sequence at the medium's arrival time.
        int minimumPreambleHits = default(30); // Required matched chips out of 32 when acquisition is enabled.
        bool modelDoppler = default(false); // Shift arriving JANUS tone frequencies using radial motion.
        bool compensateDoppler = default(sampleDecoding); // Search ±2 percent during acquisition.
        double energyDetection @unit(dBm) = default(-87dBm); // Received power threshold for declaring the listening band busy.
        snirThreshold = default(3dB);
        snirThresholdMode = "min";
        @class(JanusReceiver);
        @display("i=ardora/block/acoustic_rx");
}
