# What the receiver checks establish

At a failure probability of 0.1, the acoustic receiver rejected 1,022 of
10,000 eligible attempts. That passes the sampling check. How often would a
modem at sea lose the same packet? That question still needs field
evidence.

Use the acoustic cases to check sampling at fixed probabilities and the
radio cases to compare received power with a calculation. The last column
gives the limit of each result.

For supported features, see the [model inventory](../../../plan/pending/maritime-inventory.md).
The [verification report](../audit/verification.md) identifies the builds.
The [research guide](../../src/researchers-guide/validation.rst) explains the
calculations.

| Claim and reference | Acceptance rule | Standalone outcome and limit |
|---|---|---|
| [Acoustic probability sampling](model/acoustic/per-receiver.md) | Require 10,000 eligible attempts per profile and zero queries outside the table. Accept 913–1,089 failures at probability 0.1, 4,853–5,147 at 0.5 and 8,911–9,087 at 0.9. | Both builds gave 1,022, 5,011 and 8,994 at seed set 42. This tests sampling at three fixed probabilities. |
| [Feedback and two-band sensitivity](model/acoustic/reception-end.md) | Check three adjacent lifetimes, encoded airtime and synthetic probabilities within 1e-10. | Both builds chose robust, robust and fast. Equal-power flat and faded frames predicted 0.199 and 0.623 error probability. |
| [JANUS 008-50](model/janus/coverage.md) | Verify raw bytes, selection at 3.4 s, unsupported flags and CRC rejection. | Seven request cases passed in both builds. Separate chat tests return individual measurements using a private reply format. |
| [Living Ocean](../../../showcases/livingocean/README.md) | Match sample bytes, on-air intervals, ingress, egress, receipt, map coverage and management outcomes. | 29 positive scenarios, two rejected configurations and six legacy runs passed per build. Station 1 misses a threshold notification after one loss. The 37-point field replay checks transport only. |
| [Device and array controls](../../../showcases/livingocean/PROGRAMME.md) | Check acquisition response, energy difference, unit rejection, four noise seeds and on-air times. | Twelve trials per mode. At 48 stations, 192 deliveries with distinct slots and zero with paired slots. The independent holdout of 95 readings has 0.02895 °C mean absolute error. |
| [Doppler replay](../../../audit/ocean/modems.md) | Require normalized power error at most 0.01 and corrected retention at least 0.99. | Both first seconds passed. Later Red 1 windows failed 26 times out of 4,554. Keep the predictor offline. |
| [Short phase tracking](../../../audit/ocean/physical.md) | Freeze the 5 ms predictor and apply the existing 0.01 error and 0.99 retention gates to two new recordings. | Both pass, as does uncorrected retention on these inputs. The measured phase is an offline input. |
| [Waveform and radio energy](../../../audit/ocean/physical.md#waveform-fitted-synthetic-modem-profile-and-simulator-replay) | Separate synthetic BPSK fit and holdout frames, verify interpolation and integrate state-dependent power. | 540 failures in 999 completed attempts. The replay matched 2,119 storage observations. The modem and loads are synthetic. |
| [Live peer controls](../../../showcases/oceanaccess/live.md) | Check radio starts, clock holdouts, lost controls, stale advertisements, battery-dependent forwarding and duplicate suppression. | 15 cases per build. The peer exchanges exercise selected mechanisms with fixed topologies and bounded cycles. |
| [Cooperative sensing](../../../showcases/cooperativesensing/README.md) | Check geometry, independent target estimates during loss, unit mismatch and one effective management change. | Nine cases per build. Interpolation uses a one-dimensional field. CoAP handles a small set of requests. |
| [Autonomous observatory](../../../audit/ocean/observatory.md) | Match offered and collected records, separate sender completions from coastal delivery, verify sentinel bytes and integrate vehicle energy. | Twelve controls per build and 24 release pairs. A 15 s queue produced warnings in all eight 48-station runs despite only 12% delivery. |
| [Oxygen quality](../../../showcases/livingocean/quality.md) | Preserve raw values, separate missing arrivals from failed checks and flag the three injected spikes. | Offline gateway replay with local thresholds and a station metadata subset. |
| [Timing, access, routing and detection](../../../showcases/oceanaccess/README.md) | Require measured timing, directed adjacency, delivered identities and unique or unresolved localization on the declared grid. | Each build ran 48 trials including six moving cases, plus three rejected configurations. Fixed and moving peers, synthetic pulses and bounded UDP exchanges. |
| [Object delivery and power](../../../showcases/oceantransfer/README.md) | Check repair indices, completed bytes, reply state, preamble boundary and energy balance. | 26 core trials, two blackout fixture runs, four docking trials and nine comparisons per build including two optional MIoT cases. Motion and loads are synthetic. |
| [Stationary link budgets](../../../showcases/wireless/maritimepropagation/doc/index.rst) | Check both positive power samples against the reference for their model, within 0.0005 dB. The references are −46.639 dBm for FreeSpace, −51.598 dBm for LossyFlatSea and −119.660 dBm for SphericalEarth. | All six samples per build agreed at the published precision. This checks three geometries and model settings against the documented calculation. |
| [AIS interference](../../../tests/protocol/ais/phy-gmsk-reception.md) | With no background, require positive finite minimum and infinite mean and maximum SNIR. Restore the −117 dBm floor and require a finite 16 dB maximum. | Both builds passed cases 9 and 11. The control checks scalar power accounting, independent of the empirical accuracy of the GMSK curve. |
| [Optical power at 7.5 m](../../../audit/conformance-current/fixture-refresh.md#independent-optical-comparison) | Fit the first two measured distances and report the third residual separately from the numerical regression. | The projection was 3.80 dB below the sea-trial measurement. No accuracy threshold was set. |
| [Empirical modem accuracy](model/acoustic/empirical-per-qualification.md) | Freeze the profile, evaluation population and decision rule before comparing held-out sessions. | Open. Synthetic trials cannot qualify the modem on field recordings. |

Run each check with matching libraries. Repeat the release checks with
`MODE=debug` for the debug build.

* Acoustic sampling and stationary link budgets use `make validation`.
* For AIS interference, run
  `MODE=release tests/run-test tests/protocol/ais/M13716AisGmskInterference.test`.
* For the optical comparison, run
  `MODE=release tests/run-test tests/unit/OpticalPathLoss_1.test`.

When changing a reference, follow the [baseline procedure](../guide/change-a-baseline.md).
Keep the previous acceptance rule and record why it changed.
