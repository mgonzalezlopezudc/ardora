# How far does the evidence reach?

Suppose a vehicle reacts to an acoustic alert. Its packet layout
comes from a standard, its error probability comes from a synthetic
table and its controller knows its exact position. What does a
successful mission establish about the modem?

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

In the acoustic reference example, 160 dB source level at 1 m minus 60 dB
loss gives 100 dB received level. A flat noise spectral level of 50 dB
relative to 1 µPa²/Hz over 1,000 Hz gives 50 + 10 log₁₀(1,000) = 80 dB
relative to 1 µPa². The signal-to-noise ratio is 20 dB.

Multiplying both equivalent powers by ten preserves that ratio. Check
absolute power too, because a receiver threshold can still change its
decision. The flat-band calculation stops applying when noise varies
across the band. Integrate linear spectral density in that case.
Electrical battery drain needs its own energy model.

Justify an absolute tolerance near zero and a relative tolerance where
scale matters. Reject non-finite results explicitly. Keep numerical error
separate from physical uncertainty. A close match to the calculation
verifies the implementation of the assumptions.
