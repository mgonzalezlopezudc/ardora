# Observatory VIII · Resilient underwater sensing and communications

**Which warnings can still reach shore when a storm isolates a collector?**
In [VII](../../audit/ocean/vii/README.md) the integrated policy P9
detected 30 of 30 events in ordinary conditions and 15 during a combined
disruption experiment. The disruption occupied eight hours each day.
Only two of 17 events beginning in that window were detected. A timely
local alarm and a delayed report of the same alarm answer different
questions. Record both.

## Design fixed before validation

Start at VII revision a9c8a80a. Preserve the 2,048-site, 32-sector
geometry, daily moving 4 × 4 patches and cold starts for the primary
comparison. Use seed 899 for 30-day development. Use **40 new paired
365-day deployments**, seeds 2000 + 137j for j from 0 to 39, for normal P9 versus
the integrated VIII policy. The stride spreads starts across the 864-seed
service cycle and covers all six satellite phases. Each pair shares its calendar and indexed
environmental draws. Decisions may change the realized workloads.
Keep signed per-year differences and use one fixed two-sided 95% paired
Student interval (39 degrees of freedom) on VIII minus P9 shore
recall in percentage points. The prior P9 minus P1 comparison had a
standard deviation of 2.65 points. That would give a half-width of 0.85
points as a sensitivity illustration. The new contrast may differ.
Report the achieved width even if it exceeds one point. No early looks,
retuning, dropped failures, extra years or claims beyond the generator.
If all differences are constant, report the observed difference and
mark precision indeterminate. Do not claim a zero-width result.

Keep the development stress and counterfactual experiments separate.
Preserve P9's original within-slot timing as a reference. Model VIII
opportunities on integer minutes with a 20-minute environmental frame.
P9 keeps its +5 minute confirmation and slot-end decision. In VIII,
charge a fast full sample and processing supplement for completion at
+2 minutes, then allow collection from +3, gateway admission from +4
and shore receipt from +5. Use slot start as the conservative age and
deadline origin. Each endpoint selects its own witnesses from receipts
available by that minute. A forwarded alarm alone earns no shore credit.
An event is credited once per endpoint. Require a selected, received
witness in the active patch at acquisition, matching sector, positive
latency within 240 minutes and receipt before the exclusive horizon.
Bound witness age at decision to 40 minutes. Suppress further alarms in
the same sector for 120 minutes. Keep repeats in unmatched counts.
Report nearest-rank p95 among hits, misses, event exposure and undefined
metrics. Count all site checks for freshness (240 minutes). Avoid passing
event identities into the decision rule. Keep concurrent events in
distinct sectors and validate narrow and drifting footprints explicitly.

Research targets are normal shore recall ≥99%, combined disruption
shore recall ≥95%, ≤10 unmatched warnings per 2,920 events (rate),
normal shore p95 ≤20 minutes, local p95 ≤5 minutes, ≥99% fresh site
checks and paired half-width ≤1 point. Pool annual observations over
40 years (at most 50 unmatched warnings per 14,600 events). Check
freshness for every site at each of the 72 daily slot ends. For stress
repeat the 30 days of seed 899 with all four disruptions, first without
and then with a limited independent emergency satellite path. Use all
30 events for the 95% target (at least 29 hits). Also report the 17
onsets inside the disruption window separately. Disclose additional infrastructure,
service cost and sensor or vehicle energy. Report disruption with and
without an independent path. A total blackout can make the shore target
unattainable. Do not equate delayed history with a live warning.

## Phase 41 · Diagnosis and detection

* **U101** Reproduce both 899 controls against archived records. Run all
  16 combinations of gateway closure, missed collection, sensor losses
  and noise at the same times. Closure blocks purchased P9 capacity too.
  Retain event outcomes and isolate
  interactions by comparing matched masks.
* **U102** Compare two and three adjacent-site decisions with an adaptive
  rule on identical evidence. Require distinct identities, no row wrap,
  exact expiry controls and a recorded reason for lowering quorum.
* **U103** Exercise thin plumes, irregular patches, moving fronts and
  simultaneous events. Credit only witnesses inside the corresponding
  footprint. Report exposure and failures for each shape.
* **U104** Inject correlated instrument offsets, slow drift and shared
  interference independently of event placement. Include quiet controls
  to expose plausible false warnings.

## Phase 42 · Transport and resilience

* **U105** Produce independent collector and gateway decisions from
  received evidence. Record local, gateway and shore times and show
  which reports survive an outage.
* **U106** Drive emergency, confirmation, anomaly, routine and history
  service in the annual simulation with 5, 15, 30, 360 and 1,440 minute
  deadlines. Exercise equality, expiry, starvation, queue bounds and
  duplicate suppression. Charge control and additional traffic.
* **U107** Try another underwater bearer or collector after a failed
  attempt. React to unavailable terrestrial service with bounded
  satellite fallback. Check failed backup and delayed recovery.
* **U108** Limit redundant copies and store-and-forward relay work.
  Preserve origin, acquisition and custody across reconnection. Verify
  unique receipts, losses, pending work and finite retry budgets.

## Phase 43 · Native protocol evidence

* **U109–U110** Extend mechanism tests for T-Lohi contention,
  DACAP-inspired negotiation and Slotted FAMA grants. Exercise adverse
  schedules and reservation recovery for UWAN-MAC and R-MAC. Record
  exact implemented subsets, layering and omissions.
* **U111** Offer identical source identities and times across seven
  packet-level profiles including ALOHA and TDMA with 8, 16, 32 and 64
  contenders. Verify readiness, per-source receipts, latency, fairness,
  deadlines, energy and unresolved offers. Report failed configurations.
* **U112** Follow the acoustic record over protected whole bundles using
  LTP and TCPCLv4, and over BP fragments using TCPCLv4. Check loss
  recovery and a terrestrial failure followed by satellite retry. Keep
  incompatible profiles separate. The native agent rejects protected
  fragmentation and the LTP adapter rejects BP fragments. Never infer
  interoperability from a set of separate positive tests.

## Phase 44 · Environment and operations

* **U113–U114** Couple bathymetry and time-varying sound-speed profiles
  to link outcomes. Check acoustic, optical and magnetic sensitivities.
  Screen measured attempts per medium for provenance, independent
  acquisition groups and held-out support under the IV calibration
  contract. Exercise positive and negative ingestion controls. Report
  calibration as blocked wherever eligible measurements are absent.
* **U115–U116** Exercise localization uncertainty, reassignment, lost
  vehicles, transit, charging, service visits and explicit satellite
  tariffs in a coupled fleet study. Reconcile distance, energy and cost
  under normal operation and constrained resources. Mark synthetic
  prices and movement assumptions.

## Phase 45 · Validation and communication

* **U117** Run 16 linked districts with 32,768 individually identified
  sensors. Demonstrate cross-district interference and competition for
  shared gateways and satellite capacity against isolated controls.
  Measure fairness, queue losses and delivery. Label reduced and native
  workloads and horizons separately.
* **U118** Run the fixed annual comparison above after reviewing the
  implementation. Verify inputs, run identities, completeness, custody,
  energy and per-event scores before pooling. Preserve source hashes,
  per-run results and failure evidence.
* **U119** Map each tested mechanism to its source, check, observable
  and limitations. Add automated short regressions in release and debug
  with cross-mode comparisons. Verify the pushed VII workflow separately.
* **U120** Deliver a local report, guide, interactive offline comparison,
  animated event timeline and Fusion Qtenv video and captures from
  recorded evidence. Check desktop and mobile layouts and distinguish
  replay, measured packet times and illustrative geometry.

Review this design before implementation. Recheck corrections and record
any material changes before opening validation results. Keep the existing
book edits separate. External deployment requires separate authorization.

## Frozen implementation choices

The adaptive detector requires two distinct adjacent peers of the trigger.
With only one peer it requires both instruments to have flagged the current
and immediately preceding frame. Run the fixed pair and fixed triple on
exactly the same stream at each of three endpoints. Pool the adaptive
rule for the primary VIII outcome. Keep the P9 shore rule unchanged.
Use 20 minutes per slot for P9 latency and actual modeled minutes in VIII.

The clear VIII case enables a supplementary acoustic receiver and the
distress channel. A failed high transmission can use that receiver,
with 12 attempts per sector and frame. During disruptions successful high
transmissions can also issue a second copy, sharing that limit. An
unavailable terrestrial service can trigger a four-record-per-minute
distress service for high records after regular satellite service. These
are assumed independent resources. Compare neither, receiver alone,
distress alone and both with the same simultaneous four disruptions.
Normal acquisitions incur 0.1 mJ extra for expedited processing in VIII.

The VII control executable and its annual output use the unchanged
source. Only the 16 development masks split the original disruption.
The baseline panel can run separately while the new model is tested.
Keep annual outcomes sealed until both panels are complete. The self-review
and pilots use seed 899. Reject missing pairs, unmatched event calendars,
invalid custody or joule balances and inconsistent warning records before
estimating the contrast.

### Pre-analysis correction

A second review found that relay random stream 502 overlapped a neighbor
wake stream for instrument 101. Before opening annual results, discard
the unfinished VIII panel and regenerate all VIII runs with relay stream
3100 outside the 401–2448 wake range. Apply the 40-minute freshness
test to the preceding evidence for a persistent pair as well as both
selected observations. Add a delayed-pair control. Preserve the baseline
panel, time limits, seeds, policy definitions and fixed analysis.

## Implementation record · 28 December 2026

The [results](../../audit/ocean/viii/README.md) and
[evidence map](../../audit/ocean/viii/coverage.md) distinguish the
paired annual panel, development controls, native runs and operational
sensitivities. The [guide](../../showcases/observatoryviii/README.md)
contains the commands, interactive comparison and Fusion replay.

* Phases 41–42 separated the four stressors on all 16 masks, then
  compared three rules at three endpoints across 13 development cases.
  The combined backup met the storm detection target. Routine freshness
  remained impaired. Correlated errors still produced false warnings.
* Phase 43 exposed an IPv4 R-MAC initialization error. Correcting it
  required slots long enough for the measured control frame duration.
  The first 28 runs used offers at 550 and 610 seconds and a 1,800-second
  horizon. Keep them separate from the corrected comparison. Move all
  seven profiles to 4,750 and 4,810 seconds and extend the horizon to
  6,000 seconds to allow discovery before the first offer. The 300-second
  deadline and the number of offers per sensor are unchanged. Compare
  radio energy only within the same horizon. Gateway experiments use
  separate compatible native profiles.
* Phase 44 used the VII travel cost, finite charging and sampled
  path clearance. The medium-specific ingestion controls ran. U114
  remains open for measured calibration because none of the screened
  sources established the required independent attempt records.
* Phase 45 evaluated the 16-district workload separately. All 40
  annual pairs passed verification. The one-year diagnostic is exploratory
  and did not change the frozen policies or analysis. The difference
  in annual recall is inconclusive. The short regression is configured
  for both build modes. The [remote VII workflow](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52189922399)
  covers revision a9c8a80a only.
