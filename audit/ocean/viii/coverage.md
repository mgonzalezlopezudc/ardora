# What the Observatory VIII tests establish

Use the [study report](README.md) for outcomes and the
[reproduction guide](../../../showcases/observatoryviii/README.md)
for commands. The [plan](../../../plan/pending/maritime-u101-u120.md)
defines the targets. U101–U108 and U113–U118 are research questions.
Only the access and gateway experiments execute packets on native
OMNeT++ networks. A completed simulation can still have no deliveries.

## Detection and service

| Question and source | Check and observation | Limit |
|---|---|---|
| U101 · [P9 interventions](../../../showcases/observatoryviii/reference.py) | Check both extreme masks against VII, then compare [480 event exposures](storm/exposure.csv) under all 16 combinations. | One 30-day calendar. Removing a demand source can also free a queue. |
| U102 · [Detection rules](../../../showcases/observatoryviii/decisions.py) | [Boundary cases](../../../showcases/observatoryviii/check.py) distinguish duplicate, wrapped, stale and persistent peers. [Scores](development/scores.csv) reuse each stream for three rules. | A controlled pair activates the exception. Its benefit in the ordinary field is unresolved. |
| U103–U104 · [Field generator](../../../src/ardora/applications/observatoryviii/Field.h) | [Footprint counts](../../../showcases/observatoryviii/controls.cc) check occupancy before, during and after a patch. Compare [event delays](development/events.csv) and unmatched warnings with shared errors and a quiet control. | A quiet run has no recall denominator. Correlated errors can imitate a real patch. |
| U105 · [Endpoint observations](../../../showcases/observatoryviii/campaign.cc) | [Independent replay](../../../showcases/observatoryviii/verify_warnings.py) reselects witnesses from high readings. [Mutation tests](../../../showcases/observatoryviii/test_verify_warnings.py) change order, route, credit and multiplicity. | Replay covers adaptive decisions in the normal field. It takes the recorded receipts as input. |
| U106 · [Gateway service](../../../src/ardora/applications/observatoryviii/Service.h) | [Service controls](../../../showcases/observatoryviii/controls.cc) exercise all five exact deadlines and expiry a minute later, priority displacement, reserved service and the exclusive horizon. Reconcile [class totals](annual/traffic.csv). | Minute-level service uses abstract capacity. |
| U107–U108 · [Relay and queue](../../../showcases/observatoryviii/campaign.cc) | Compare [neither, receiver, satellite and both](development/runs.csv). Check failed backup, duplicate after expiry, retained history on reconnection and custody balance. | The backup services are independent by assumption. Identity and custody apply to model records, with no disk recovery. |

## Native access and delivery

* **U109** uses [T-Lohi](../../../tests/protocol/acoustic/TLohi.test),
  [Slotted FAMA](../../../tests/protocol/acousticfama/SlottedFama.test)
  and its [retry case](../../../tests/protocol/acousticfama/SlottedFamaRetry.test).
  The [fixture log](mac/native-fixtures.log) records the debug runs.
  The [eight-source controls](../../../showcases/observatoryviii/mac/controls.py)
  separate binary tone backoff, lost CTS, WARNING and lost application
  acknowledgements. A duplicate at the sink can accompany a single
  delivered observation. Distance negotiation runs above ALOHA.
* **U110** observes UWAN cycle loss and R-MAC schedule learning.
  [R-MAC checks](../../../showcases/rmac/check.py) compare radio airtimes,
  discovery offsets, delays, grants and data bitmaps with the geometry
  and UDP deliveries. The [startup correction](../../../src/ardora/linklayer/oceanmac/RMac.cc)
  rejects an undersized slot. The [VII rerun](rmac-vii.csv) checks its
  effect on a smaller network. To reproduce it after rebuilding, run
  `python3 showcases/observatoryvii/mac/benchmark.py --profiles Rmac --jobs 2 --output "$work/rmac"`
  and `python3 showcases/observatoryvii/mac/verify_recordings.py "$work/rmac"`.
* **U111** compares [seven configured stacks](../../../showcases/observatoryviii/mac/README.md).
  The [access record](mac/README.md) separates earlier startup conditions
  from the corrected load. Count unique sink receipts by source, including
  zeros. Missing all deliveries leaves fairness undefined. Inspect setup
  separately from channel contention. A common application schedule does
  not equalize control overhead or sleep time.
* **U112** follows one observation through the [gateway cases](gateway/README.md).
  The [checker](../../../showcases/observatoryviii/gateway/check.py)
  verifies [bytes and times](gateway/events.csv) alongside [transport
  counters](gateway/counters.csv). The wrong-key control distinguishes
  LTP completion from application acceptance. The terrestrial timeout
  and timely confirmation distinguish retry from unconditional duplication.
  The application adapter uses an ideal local receipt signal.
  FragmentTcp observes local reassembly under the
  [BPv7 profile](../../../doc/project/evidence/protocol/bpv7/standards.md).
  This is limited evidence for [BP-F-FRAGMENTS](../../../doc/project/evidence/protocol/bpv7/features.md).
  Ordering, gaps and overlap belong to [BP-C-FRAGMENTS](../../../doc/project/evidence/protocol/bpv7/checks.md)
  and its [separate fixture](../../../tests/protocol/dtn/BundleReassembly.test).
  Protected transfer, BP fragmentation and convergence-layer restart
  have distinct applicability. No independent peer interoperability was tested.

## Environment, scale and reproducibility

| Question and source | Check and observation | Limit |
|---|---|---|
| U113–U114 · [Propagation](../../../showcases/observatoryviii/operations/study.py) | [Path and docking checks](../../../showcases/observatoryviii/operations/test_study.py) vary bottom clearance, sound speed, turbidity and alignment. [Ingestion controls](../../../showcases/observatoryviii/operations/test_ingestion.py) exercise the data contract. | [Field calibration remains blocked](measurements.md). Nine path samples can miss a narrow obstruction. |
| U115–U116 · [Fleet operations](operations/README.md) | Compare [six cases](operations/summary.csv) and reconcile task ownership, reassignment, visits, charging, energy and satellite charges in the [traces](operations/results.json). | Five tasks, synthetic prices and a 1,600-minute horizon. |
| U117 · [Linked districts](region/README.md) | [Archive checks](../../../showcases/observatoryviii/region/verify.py) reconcile offers, receipts, contacts and capacity using the study validator. [Results](region/summary.json) separate interference from backhaul constraints. | One reading per sensor for each of three seeds. Sharing also changes total capacity. |
| U118 · [Paired analysis](../../../showcases/observatoryviii/compare.py) | Check calendars, hashes, power and custody before scoring [40 pairs](annual/pairs.csv). The [single-miss replay](../../../showcases/observatoryviii/inspect_miss.py) is post-analysis. | Only one pair differed in recall. The interval includes zero. |
| U119 · [Maritime checks](../../../tests/maritime/maritime.py) | The [workflow](../../../.github/workflows/verification.yml) compares release and debug runs, scores, events and traffic for three short cases. The [VII workflow](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52189922399) passed separately. | VIII was exercised locally in both modes. CI excludes the long campaigns. |
| U120 · [Interactive comparison](../../../showcases/observatoryviii/doc/explorer.html) | [Extraction](../../../showcases/observatoryviii/extract.py) derives the [timeline](replay.csv) used by the explorer and [Fusion Qtenv replay](../../../showcases/observatoryviii/doc/replay/README.md). | The replay presents recorded counts and decisions on an illustrative layout. It does not simulate packet propagation. |
