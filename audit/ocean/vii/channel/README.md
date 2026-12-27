# Propagation and calibration evidence

The solver file check and analytical controls are reproducible from the
[channel directory](../../../../showcases/observatoryvii/channel/README.md).
No field dataset was supplied. Field calibration remains blocked; passing a
synthetic gate does not establish a predictive packet-error model.

## Solver output

The check reads all 30 committed, previously generated [moving BELLHOP
jobs](../../../../tests/module/data/acoustic-generated/moving/) and verifies
input and arrival hashes against the [provenance](../../../../tests/module/data/acoustic-generated/moving/playback/bellhop-provenance.json),
then recomputes power sum, first arrival and power-weighted RMS spread from
individual rays and matches `links.csv`. The solver SHA-256 is
`0bdbe3b62ed0ef920a4c9ce5f3efb0e1f956072a798db74cc5c074ec349520e7`.
The script does not invoke that executable afresh.

At the first outbound sample the direct path and one surface bounce have
combined power gain 8.81125e-5, first arrival 0.100000001 s and RMS spread
0.000442466 s. At the final outbound snapshot these are 7.82155e-5,
0.106190473 s and 0.000416862 s. Both endpoints are at 10 m depth; the
receiver changes range. The 1000 m flat bottom contributes no paths to these
arrivals. Three separate frequency jobs (9.44, 11.52 and 13.6 kHz) give the
same moments in this lossless synthetic geometry; this does not demonstrate
frequency-dependent absorption. Motion is represented by discrete frozen
geometries, not a time-varying Doppler solution. The separate VI snapshots vary
sound speed and bottom together; they cannot isolate a bottom effect and are
not used as calibrated ground truth here.

## Native and analytical controls

| Effect | Test and limit |
|---|---|
| Depth, sound-speed profile, surface and bottom paths | [AcousticSspPropagation_1](../../../../tests/unit/AcousticSspPropagation_1.test) compares integrated travel times and reflected geometry; these are analytic model paths, not full ray solves. |
| Range and frequency | [AcousticPathLoss_1](../../../../tests/unit/AcousticPathLoss_1.test) tests spreading and Thorp absorption against a numeric reference. |
| Motion and Doppler | [AcousticDoppler_1](../../../../tests/unit/AcousticDoppler_1.test) tests radial versus transverse speed, 20 Hz shift and configured penalty; this is a model, not the solver's motion output. |
| Multipath and interference | `solver_checks.py` checks the two ray moments; [ImportedAcousticOverlap_1](../../../../tests/module/ImportedAcousticOverlap_1.test) checks arrival ordering and received identity under overlapping signals, including a zero-gain control. |
| Noise | [AcousticBackgroundNoise_1](../../../../tests/unit/AcousticBackgroundNoise_1.test) tests the configured noise model, not a measured site spectrum. |
| Optical line of sight and extinction | [OpticalPathLoss_1](../../../../tests/unit/OpticalPathLoss_1.test) checks beam and field-of-view geometry and direct-path attenuation. `synthetic_controls.py` independently shows the e^(-c r) factor at 10 m for c = 0, 0.1 and 0.2 per metre: 1, 0.368 and 0.135. Other optical factors are held fixed. |
| Coil orientation | `synthetic_controls.py` projects a fixed on-axis field onto a small pickup normal: relative power at 0°, 45° and 90° is 1, 0.5 and 0. This is an analytical illustration, not native simulation: [InductionPathLoss](../../../../src/ardora/physicallayer/wireless/induction/InductionPathLoss.cc) assumes coaxial loops and has no rotation input. |

## Calibration gate

The new importer reads provenance and hashes, checks the IV gate's
predeclared acquisition-group split, rejects inadequate inventory before reading
outcomes and checks complete outcome joins. It then fits on calibration groups
and computes held-out bin residual intervals. Missing detections remain failures
in the eligible-attempt denominator. It uses the IV bins, 0.05 family alpha,
0.10 equivalence tolerance and the weighted-group bound. Even with zero residual,
239 equally weighted holdout groups in a bin are inadequate and 240 just meet
the half-width requirement; nonzero residual can require more. The declared
acquisition groups must be independently justified, not merely relabeled.

Synthetic file ingestion with 2,100 groups passed; controls rejected omitted
provenance, changed outcome file, a split leak and insufficient group support.
The [IV calibration report](../../../../showcases/observatoryiv/CALIBRATION.md)
records other negative and denominator controls and its SODAC field screen.
The manifest and a passing bound cannot authenticate data rights, timestamps,
decoder, pre-outcome eligibility, independent acquisition groups or that the
predictor was frozen before holdout access. No real outcomes were evaluated.

The six native propagation and overlap fixtures listed above passed in release mode on 28 December 2026 using the prebuilt ARDORA library.
