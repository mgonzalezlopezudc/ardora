# Observatory IV — autonomy over 90 days

**Harvesting kept the simulated instruments available at day 90.** Across
30 paired seeds, all 512 battery-only instruments were offline at the
end of every deployment. Every instrument with harvesting could afford
another sample. This is the only one of six policy contrasts whose
simultaneous 95% interval excluded zero.

[Programme](../../../plan/pending/maritime-u51-u60.md) ·
[Reproduction commands and model](../../../showcases/observatoryiv/README.md) ·
[Earlier regression record](../iii/README.md)

## Study outcomes

Means from [90 deployments](runs.csv), with one run per policy per seed.
Offers and receipts are rounded to the nearest report. The freshness
denominator includes all 3,317,760 site checks per deployment, even
after depletion. Recall counts detected events out of 90 onsets.

| Policy | Offers | Receipts | Fresh | Recall | Charger input |
| --- | ---: | ---: | ---: | ---: | ---: |
| Battery only | 126,128 | 122,265 | 32.37% | 12.78% | 343.98 MJ |
| Harvest | 368,640 | 259,135 | 68.60% | 24.26% | 343.98 MJ |
| Managed | 345,750 | 335,193 | 89.33% | 33.19% | 293.50 MJ |

Managed instruments deferred about 22,890 offers per deployment. Their
vehicles could also choose a secondary relay and end charging early.
The design cannot attribute the receipt difference to a single change.
Even a fresh map can miss an hour-long front between three-hour samples.
The 31 µW input was chosen after a separate pilot on seed 699 to exercise
low-power operation. This choice limits generalization.

The [paired intervals](inference.json) use a Hoeffding bound for differences
in [−1, 1] with a Bonferroni correction across six comparisons. The radius
is 60.45 percentage points before clipping. Harvest minus battery-only
offline fraction lies between −100 and −39.55 points. Both freshness
contrasts, both recall contrasts and the remaining offline contrast
include zero. No overall policy ordering follows.

Seed 704 experienced the shared interruption in wave 362. Each powered
policy lost all 489 eligible receipts. Depletion had already left the
battery-only policy with none eligible. There was one interruption in 30
independent trials. The exact 95% binomial interval is 0.084% to 17.22%.
The imposed probability was 2%. Enumeration gives 97.83% coverage there
and a minimum of 95.37% on the tested grid. This exercise checks the
estimator under known forcing. It cannot establish field reliability.

## What was exercised

* **Phase 16.** [Hosted verification](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52171717063)
  passed for the [U50 baseline](https://github.com/mgonzalezlopezudc/ardora/commit/22c95f88).
  The earlier record documents the 739-run reproduction. For IV, local
  debug and release runs agreed byte for byte on the contact table,
  three-day summaries and calibration results.
* **Phases 17–18.** The simulation retains storage and wear across two
  restarts of the 30-day environmental forcing. Each run completed 5,757
  ordinary tasks with three emergency returns. Minimum centre separation
  was 4.327335 m against a 2.30 m requirement. The [traffic checks](../../../showcases/observatoryiv/TRAFFIC.md)
  assume bounded uncertainty, known current and ideal turns. This is
  a model check with no vehicle safety certification.
* **Phase 19.** The [native contact](../../../showcases/nativeobservatory/README.md)
  delivered 512 reports through eight isolated domains in 91 seconds.
  Inspect the [contact table](window/sites.csv) and [packet trace](window/Fleet.log).
  Eight cases include failures and an independent Python application
  peer. The checker rejected 14 malformed inputs and trace changes.
  The longer campaign reuses this stationary contact with added losses.
  It cannot test changing contention or equipment interoperability.
* **Phase 20.** [Field qualification](../../../showcases/observatoryiv/CALIBRATION.md)
  remains blocked. The candidate provides at most 32 holdout groups
  overall against at least 240 per bin. The [calibration exercise](calibration.json)
  used synthetic data only, with 1,260 training and 840 validation groups.

## Reproduction record

The [manifest](manifest.json) identifies the inputs and expected pairs.
[Library hashes](libraries.json) identify the local native builds. Two
release studies produced identical summaries, inference, manifests,
calibration results and [reference trace checksum](reference.sha256).
The independent Python scorer reconstructed freshness, warnings, receipts
and energy balances from the full managed trace for seed 700. For all
other pairs it checked the aggregate records. Recreate the large trace
with the study command linked above. The [timing](cost.txt) records
19.09 seconds elapsed and 4,852 KiB peak resident memory for the optimized
campaign, excluding compilation, native contact runs and scoring.
