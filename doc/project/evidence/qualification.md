# What the receiver checks establish

Use the [model inventory](../../../plan/pending/maritime-inventory.md) for
supported features. This register narrows each result to a specific claim.
The [verification report](../audit/verification.md) identifies the builds
and the [research guide](../../src/researchers-guide/validation.rst)
explains the calculations.

| Claim and reference | Acceptance rule | Standalone outcome and limit |
|---|---|---|
| [Acoustic probability sampling](model/acoustic/per-receiver.md) | For 10,000 eligible attempts per synthetic profile and no queries outside the table, accept 913–1,089, 4,853–5,147 and 8,911–9,087 failures respectively. | Both builds gave 1,022, 5,011 and 8,994 at seed set 42. This tests sampling at three fixed probabilities. |
| [Stationary link budgets](../../../showcases/wireless/maritimepropagation/doc/index.rst) | Both positive samples must match −46.639, −51.598 or −119.660 dBm for the corresponding model within 0.0005 dB. | All six samples per build agreed at the published precision. This checks three geometries and model settings against the documented calculation. |
| [AIS interference](../../../tests/protocol/ais/phy-gmsk-reception.md) | With no background, require positive finite minimum and infinite mean and maximum SNIR. Restore the −117 dBm floor and require a finite 16 dB maximum. | Both builds passed cases 9 and 11. The control checks scalar power accounting, independent of the empirical accuracy of the GMSK curve. |
| [Optical power at 7.5 m](../../../audit/conformance-current/fixture-refresh.md#independent-optical-comparison) | Fit the first two measured distances and report the third residual separately from the numerical regression. | The projection was 3.80 dB below the sea-trial measurement. No accuracy threshold was set. |
| [Empirical modem accuracy](model/acoustic/empirical-per-qualification.md) | Freeze the profile, evaluation population and decision rule before comparing held-out sessions. | Open. Synthetic trials cannot qualify the modem on field recordings. |

Run `make validation` for the first two rows and
`MODE=release tests/run-test tests/protocol/ais/M13716AisGmskInterference.test` for
the third. Run `MODE=release tests/run-test tests/unit/OpticalPathLoss_1.test`
for the optical comparison. Repeat with `MODE=debug` in an environment with matching debug
libraries. For a changed reference follow the [baseline procedure](../guide/change-a-baseline.md).
Keep the previous acceptance rule and record the reason for the change.
