# Observatory V — detecting short events at sea

Can faster local sensing and corroboration improve event detection without
exhausting storage? [Observatory IV](../../audit/ocean/iv/README.md) measured
33.19% recall with three-hour sampling. A different geometry, workload
and channel prevent direct numerical comparison. Keep a periodic control
inside V. Targets are objectives, never test assertions.

## Phase 21 — sense and corroborate

* U61. Extend the IV energy ledger concept to 1,024 sources in 16 sectors.
  Compare synchronous three-hour sampling with rotating sentinels, local
  threshold wake-ups and follow-up observations. Charge for sleep, sensing,
  attempts and failures. Count expiry, depletion and spill.
* U62. At shore compare one high report with two distinct nearby high sites
  acquired within 40 minutes. Suppress repeated warnings in the same sector
  for two hours. Test duplicate sources, stale reports, isolated spikes,
  false alarms and late arrivals. Only received reports may drive dispatch.

## Phase 22 — moving acoustic links

* U63. Build a reduced channel using the native coastal and imported-channel
  models as references. Vary sound speed, paths, Doppler and noise with
  time and position. Document units, synthetic assumptions and delay bounds.
* U64. Recompute arrival overlap, interference and adaptive rate for moving
  collectors in adjacent sectors. Test interference against isolated
  transmissions and vary range and motion. The previous stationary window
  remains available as a separate native control.

## Phase 23 — underwater networking

* U65. Use the existing tone and FAMA implementations and OceanAccess distance
  controls as references for three explicitly reduced profiles inspired by
  T-Lohi, DACAP and Slotted FAMA. Compare on identical packets, geometry and
  keys. Report useful throughput, latency, sender energy and fairness.
  Document omitted exchanges. These runs cannot establish protocol parity.
* U66. Implement bounded store-and-forward queues, alternate next hops,
  energy-aware opportunistic routing and recovery after a shared outage.
  Exercise retry, expiry and delivery through multiple collectors. Respect
  unique report identity and a 1,200 s collection slot. This queue model
  does not implement BPv7 wire semantics.

## Phase 24 — fleet decisions

* U67. Extend the IV traffic and mission concepts to 16 vehicles. Bid for
  event response using delayed observed demand and reserve charging slots.
  Compare with fixed assignments. Check task and charger conflicts.
* U68. Bound motion and localization uncertainty, incorporate cooperative
  position fixes, exclude obstacles and exercise vehicle failure and return
  to service. Check separation and energy over the full clock. Qualify
  discrete approximations separately from continuous vehicle safety.

## Phase 25 — qualification and campaign

* U69. Accept independent time-indexed external link observations through a
  strict interchange format. Test a separately implemented peer, malformed
  records, time and identity mismatches and replay effects. Preserve the
  [field evidence gate](../../showcases/observatoryiv/CALIBRATION.md).
  Synthetic fixtures cannot qualify a modem or demonstrate hardware interop.
* U70. Freeze inputs before the campaign. Run 180 days (12,960 slots) on
  12 paired seeds 800–811, with identical indexed external forcing. Use
  a single fixed access profile across policies. Compare periodic single
  alerts, adaptive single alerts, adaptive corroboration, then corroboration
  with responsive fleet and alternate routes. The final contrast combines
  dispatch and routing. Separate matched access trials cover all profiles.
  Archive every summary, reference timeline, input hashes, reproduction
  instructions, interactive explorer and Fusion Qtenv replay captures.

Score every site at each slot end including silent sites. Fresh means a
received sample at most four hours old. Generate one hidden one-hour event
per day within one sector plus independent nuisance spikes. Match the first
warning in that sector within four hours of onset, once. Count all unmatched
warnings. Censor at the exclusive deployment end. Report final inability
to power a sample separately from intentional sleep. Evaluate the final
policy against 95% freshness, 80% recall and at most 1% offline. Report
descriptive paired outcomes and seed ranges without population claims.
Reject missing pairs and inconsistent counters. Independently rescore a
reference timeline and run compact release/debug regressions. Integrate
checks into CI and publish the programme through the repository.

## Acceptance details

Use delayed local bids, loss and expiring leases. Recover failed owners.
Check continuous closest approach between linear substep endpoints and
a crossing hidden by endpoint-only tests. For urgent reports use at most
two distinct collector paths per slot. Debit both attempts, retain on
total loss and suppress duplicate deliveries by source and acquisition.
Use the separate native IV packet archive as an independently produced
simulation input. Translate its observations with a Python peer, feed
the C++ service endpoint and check returned identities and delays.
Record blocked field qualification separately.

Use a 3 by 3 site patch inside one sector. Generate onset between slots
6 and 59 of each day, so matching windows cannot overlap. Require an
alert supported by an actual in-patch reading acquired during the event.
A pre-onset reading arriving later cannot score. When several events
could qualify, consume the earliest unmatched onset. Exercise adjacent
days, late spikes and duplicate witnesses. Use tone access for the
campaign, and reserve seed 799 for pre-study controls.

Require a forced double success through two distinct collectors with
exactly one application receipt. Also replay actual externally generated
BELLHOP propagation delays from the tracked relay jobs, preserving their
original direction, epoch and units in an isolated link test. Keep these
separate from IV delivery times and from the synthetic campaign geometry.
Neither source is a field measurement.

## Implementation record

See the [study results and limitations](../../audit/ocean/v/README.md)
and [reproduction guide](../../showcases/observatoryv/README.md).
