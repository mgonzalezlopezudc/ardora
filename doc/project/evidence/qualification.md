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
