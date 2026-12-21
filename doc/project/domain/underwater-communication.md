# Underwater communication

Evaluate overlap at the receiving endpoint. A later departure can arrive
first when two paths have different delays. The overlap fixture exercises
both center-frequency and frequency-resolved attenuation.

## Acoustic path

1. Preserve transmission time, endpoint identity, coordinate frame and
   the dataset's sampling instant. Report missing links and off-grid
   inputs according to the declared interpolation policy.
2. Keep pressure reference, bandwidth and the definition of signal
   quality consistent between the source, noise and receiver profile.
   Check absolute received power as well as their ratio.
3. Count eligible decoding attempts separately from energy detection,
   sensitivity rejection and failures after a draw. Repeated inspection
   of one reception must not consume another random number.

In `tests/module/ImportedAcousticOverlap_1.test`, compare a lone packet
with a second arrival of zero gain. Then change delay so the secondary
arrival precedes the primary. Check arrival order and delivered identities
alongside the minimum signal-to-noise-and-interference ratio.

## Optical path

Keep transmitter beam angle and receiver field of view independent.
At fixed range rotate one endpoint at a time just inside, on and outside
each half-angle. Check invalid orientation and the minimum distance
separately. A zero gain outside the beam and an invalid geometry call for
different diagnoses. The direct-path calculation in
`tests/unit/OpticalPathLoss_1.test` assumes uniform water. Extending it
to scattering needs an independent reference.
