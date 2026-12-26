# How far does the evidence reach?

![The packet format comes from a standard and the error rate is assumed. The simulated result still needs a check at sea.](../../src/chapter-art/photorealistic/evidence-at-sea.svg)

An acoustic alert gets through and the vehicle completes its mission. The
packet layout came from a standard. The receiver drew its error probability
from a synthetic table. The controller knew its exact position.

Which part of that result would you use to choose a modem for a sea trial?

Classify each part of the result separately. Use the table to name
the basis of each claim, then check the inputs and an independent
calculation before comparing model output with measurements.

| Basis | Evidence to retain |
|---|---|
| Standards-derived | Edition, clause, supported subset, peer-visible check and excluded options |
| Analytical | Equation, units, validity range, reference calculation and error tolerance |
| Synthetic | Generator or chosen values, seed, purpose and sensitivity to the choice |
| Waveform-calibrated | Waveform settings, fitted receiver profile, matching packet conditions and independent checks |
| Field-validated | Independent measurements of the same observable, operating conditions, uncertainty and residual errors |

## Specify inputs before comparing outputs

Distinguish tool defaults, standard requirements, measurements and choices
made to explore sensitivity. For imported data retain the origin, version,
digest, permitted use, conversion command, coordinate frame, time origin,
interpolation and out-of-range policy. A digest identifies bytes. It cannot
establish that a recording represents the target deployment.

Separate calibration and evaluation units before fitting. Reserve entire
deployments when repeated packets share a channel realization. Report the
held-out conditions and failures. If no independent set exists, describe
the fit and leave predictive accuracy open.

## Check the scale independently

Suppose a source produces a level of 160 dB at 1 m and the path loss is 60 dB.
The receiver sees 100 dB. For both sound levels the reference pressure is 1
µPa.

The noise level is 50 dB relative to 1 µPa²/Hz across the band. The receiver
admits 1,000 Hz of that noise. Integrating across this flat band adds 10
log₁₀(1,000) = 30 dB. Subtract the resulting 80 dB noise level from the 100 dB
signal level to get a signal-to-noise ratio of 20 dB.

Multiplying both equivalent powers by ten preserves that ratio. Check
absolute power too, because a receiver threshold can still change its
decision. The flat-band calculation stops applying when noise varies
across the band. Integrate linear spectral density in that case.
Electrical battery drain needs its own energy model.

Justify an absolute tolerance near zero and a relative tolerance where
scale matters. Reject non-finite results explicitly. Keep numerical error
separate from physical uncertainty. A close match to the calculation
verifies the implementation of the assumptions.
