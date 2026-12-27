# Third underwater development programme — Autonomous Underwater Observatory III

**Status — proposed implementation plan for phases 11–15.** Start by tracing
one seabed reading through a collecting autonomous underwater vehicle (AUV)
and a surface gateway to shore. Then measure when the fast fleet model gives
the same policy decision as the packet network.

The target is a 30-day deployment off A Coruña, Galicia, with 512 instruments,
eight AUVs, multiple surface gateways and charging stations. The study will
ask whether a fleet can warn shore about more environmental events without
exhausting instruments early or reporting an obsolete temperature map.
Scale, durations, test thresholds and seeds below are proposed engineering
choices. Record changes and their rationale before evaluating held-out runs.

## Starting point and order of work

The [previous programme](maritime-u31-u40.md) produced two useful scales.
The [fleet study](../../audit/ocean/deployment.md) tracks individual sensor
queues but transfers a batch using service times. The [packet experiments](../../audit/ocean/qualification-6-10.md)
exercise simulated radio and protocol decisions on smaller networks. A completed
vehicle visit can return an empty manifest. Only the shore application can
establish delivery.

| Phase | Packages and accountable component | Required input | Exit evidence |
|---|---|---|---|
| 11. Packet integration | U41 fleet transport, U42 link and routing modules | Frozen phase 10 controls | Verified end-to-end bytes, failure traces and a protocol compatibility matrix |
| 12. Physical environment | U43 channel preparation, U44 receiver and energy models | U41 direct link, U42 interfaces for receiver integration | Coastal inputs, reference predictions, synthetic holdout results and a separate measured-data decision |
| 13. Navigation | U45 ranging observations, U46 navigation filter | U41 timestamps, U42 packet service and U43 geometry | Position errors, uncertainty coverage and denied-fix behavior |
| 14. Fleet autonomy | U47 task allocation, U48 sampling and charging | U42 communication, U44 energy and U46 estimates | Distributed recovery, exclusive berths and reconciled energy |
| 15. Demonstrator | U49 gateway and scenario integration, U50 experiment runner | U41–U48 for integration, U49 for the final study | Packet-level deployment, paired scale study, reproducible public showcase |

Develop U43 alongside U42 after the direct link works. Prepare test geometry
for U45 while the coastal inputs are reviewed. Define U50's manifest and
start its development-only runtime pilot with U41. Repeat it after each
major integration. Reserve held-out inputs before tuning any component.
Keep maritime code in ARDORA and test against stock INET. Preserve the earlier configurations and
expose new behaviors through explicit module or configuration selections.

## Phase 11 — Connect fleet decisions to packet delivery

### U41. Establish a common transport contract

1. **Freeze the baseline.** Identify the base revision and capture a reproducible
   snapshot of all phase 6–10 changes, including untracked inputs.
   Record source and input hashes, build modes, dependency versions and hosted verification status.
   Repeat the [78-run study including its nine controls](../../showcases/observatoryfleet/README.md)
   in release and debug before refactoring. Repeat after extraction and
   compare trials, controls and paired differences with the archived tables.
   Resolve discrepancies before integrating the new path.
2. **Separate responsibilities.** In [Fleet.cc](../../src/ardora/applications/observatoryfleet/Fleet.cc)
   isolate acquisition, vehicle storage, contact management, transfer and
   shore scoring. Preserve the current batch path as the default. Give the
   batch and packet implementations the same submit, receive, expire and
   contact-close events. Exactly one implementation owns transport time,
   losses and radio energy for each hop. Keep the legacy four-sector
   network intact. Build a separate minimal fixture with configurable
   endpoints now, so U41 can run before U47 generalizes dispatch.
3. **Define identity before encoding.** Give each observation a stable
   instrument ID, boot epoch and sequence number. Carry acquisition time,
   clock domain, quantity, unit, value and validity. Keep a separate attempt
   ID for each transmission. Keep bearer, attempt and fragment metadata
   outside the immutable observation bytes. Advance the epoch before
   sequence reuse, including after a restart.
   Use global IDs wide enough for all endpoints. The current UWAN,
   MU-Sync and routing implementations restrict peer IDs to 1–255.
   Widen the versioned formats or scope local addresses to explicit
   domains with unambiguous translation. Test 255, 256, 512, roaming and
   simultaneous reuse of a local address in different domains. Specify
   byte order, lengths, version, clock conversion, maximum payload and
   fragmentation rules. Compute airtime and energy from actual serialized
   lengths. Keep the 41-byte assumption confined to the legacy profile.
   Test golden bytes, truncation, duplicate fragments, sequence wrap and restart.

   Preserve raw acquisition timestamps and their clock correction version.
   Convert them with the mapping valid at acquisition. A later clock step
   must not relabel old readings. Define a maximum time uncertainty for
   freshness decisions. Withhold an unresolvable reading from the live map
   and warning detector while counting valid transport separately. Test
   arrivals spanning a backward clock step and an expired mapping.
4. **Build the smallest complete network.** Use one instrument, one AUV,
   one buoy and one shore endpoint. Transfer one reading acoustically,
   retain it during movement, offload over a second acoustic contact
   and forward to shore over a controlled wired link. Compare source bytes
   with an independent shore decoder. Derive arrival bounds from
   serialization, travel, queuing and propagation times. No direct
   delivery of observation objects may bypass a packet-mode hop.
5. **Break the path.** Close contact one tick before, exactly at and one
   tick after transfer completion. Define contacts as half-open intervals.
   For data reception at time t, close at t − 1 tick, t and t + 1 tick.
   Only the last case admits the complete frame. Check the acknowledgment
   separately. In a long contact, lose the first acknowledgment after
   successful offload. Require a retry, duplicate suppression and one
   unique delivery. Independently disable the shore port and require buoy
   acceptance with zero shore deliveries. Retain the traces.

   Add a second sender to the acoustic hop. Use an always-listening
   receiver with INET's single-reception behavior and a deterministic
   minimum signal-to-noise-and-interference ratio threshold. Disable
   retries, carrier sensing and backoff for this control. Set equal
   received powers so either frame succeeds alone and the overlapping
   portion falls below threshold. Start the second arrival halfway
   through the first frame. Require two transmissions and two arrivals.
   The receiver attempts the first frame, which fails from interference,
   and suppresses the second. Require zero successful decodes. Reverse
   the arrival order, then separate the arrivals by a positive guard
   and require two attempts and two unique deliveries.
6. **Run an equivalence control.** With fixed geometry, no loss, no contention
   and identical service costs, require identical delivered identities,
   payloads and terminal reasons. Compare event times within one simulation
   tick per independently rounded interval. Use a matched deterministic
   adapter for this control and keep the original stochastic batch model
   unchanged. Reconcile energy from state durations. Profile event count,
   peak memory, output volume and wall time.

### U42. Move access and forwarding into reusable INET modules

1. Map each paper mechanism to code, a stimulus and an expected observation.
   Use [R-MAC](../../showcases/rmac/README.md) as the native interface
   example. Move [UWAN](../../showcases/oceanmac/README.md) queueing,
   wake scheduling, HELLO recovery and guard calculation into a selectable
   MAC. Keep the UDP experiment as a regression reference.
2. Extend R-MAC with refresh, drift, membership changes and expired grants.
   Drive protocol timers from the local clock where specified. Exercise
   [MU-Sync](../../showcases/oceanaccess/musync.md) acquisition, steps,
   holdover and expiry during a reservation. Verify that a clock correction
   cannot duplicate or silently skip a still-valid transmission. Check
   forward and backward steps, including a step across the scheduled
   instant. Require one transmission in the valid control and none after
   grant expiry. Log cancellation and renegotiation when a step would
   put the transmission outside the receiver's window.
3. Extract [VAPR and energy-aware depth-based routing](../../showcases/oceanrouting/README.md)
   from the UDP overlay into selectable network-layer forwarding modules.
   Define next-hop selection, neighbor discovery, packet tags, hop limits,
   duplicate lifetime and energy feedback. Replace ideal peer coordinates
   with timestamped neighbor observations in the deployment configuration.
   Define selection and eviction when more than 32 neighbors or candidates
   compete. Exercise 31, 32 and 33 neighbors separately from the active
   forwarding list. The [energy-aware timer](../../src/ardora/networklayer/oceanrouting/OceanRouting.cc)
   doubles the priority delay by list position. With the default one-second
   slot, zero-based rank 7 waits at least 128 s, beyond the default 120 s
   duplicate lifetime. Limit active ranks before scheduling so the deadline
   is representable and precedes packet and duplicate-state expiry.
   Revalidate the route, packet lifetime and suppression state before
   forwarding. Test the last admissible and first excluded ranks without
   overhearing, then expire a route during the hold.

   For energy-aware forwarding, count
   unique receipts against explicitly advertised offers per source, epoch
   and feedback window. Merge overlapping sink receipts by identity.
   Test delayed, reordered and duplicate feedback across a restart.
4. Test both routing policies with both MACs. Check whether each interface
   supports broadcast and overhearing before enabling a pairing. R-MAC's
   current unicast framing needs an explicit broadcast service or a tested
   alternative for candidate coordination. Include clock discovery and
   route advertisements in that check. Validate the full encoded size
   against each interface MTU, including candidate lists and headers.
   Exercise the last fitting byte and first oversized frame. Budget
   discovery slots, control airtime and worst-case propagation per domain.
   Reject incompatible configurations at initialization. Exercise a depth
   void, relay departure, late join,
   partition, moving sink, depleted relay and restored path.
5. Publish the pairing matrix with successful paths, unsupported combinations,
   control airtime, retries, fairness and joules per unique delivery.
   Require at least one complete native path per policy and MAC. Qualify
   interoperability with external peers only against independent wire evidence.

## Phase 12 — Model the coastal channel and power budget

### U43. Prepare the Galician environment

1. Start with the [A Coruña telemetry route](../../showcases/underwater/coruna/doc/index.rst).
   Inventory bathymetry, coastline, station observations, currents, sound-speed
   profiles and ambient noise. Record source, license, checksum, date, spatial
   coverage, units, coordinate system, vertical datum and missing-data rules.
   Mark synthetic gap fills and exclude them from measured accuracy claims.
2. Convert positions once into a common local metric frame. Check known
   landmarks, depth signs, wet cells and the time origin. Reject routes
   through land or below the seabed. Test grid edges and missing profiles.
3. Generate ray arrivals offline for selected source, receiver, depth and
   time cells. Record solver version, configuration and convergence checks.
   Reuse the [channel importer](../../src/ardora/physicallayer/wireless/acousticimport/ImportedAcousticPropagation.cc).
   The [mobile replay](../../showcases/acousticmobilereplay/README.md)
   binds predefined tracks. Retain it for prescribed motion. Add a spatial
   lookup for replanned paths using actual endpoint geometry and time.
   Bound interpolation errors on withheld cells, distinguish missing data
   from a blocked path and reject unsupported queries explicitly.
   Test a diversion from the planned track and a query beyond the grid. Verify
   departure coverage through the last transmission, including delay,
   packet duration, cache retention and simulation time limits.

   The [version 2 import limits](../../src/ardora/physicallayer/wireless/acousticimport/AcousticChannelData.ned)
   default to 128 endpoints, 16,384 directed links, one million frequency
   rows and 64 MiB. Keep legacy guards. Budget the spatial lookup by
   active cells and time slices. Verify identical answers with and without
   cache eviction on a small grid and profile memory at flagship density.
   The [existing importer](../../doc/project/evidence/model/acoustic/imported-channel-runtime.md)
   reports delay spread as a diagnostic. Export individual path delays
   and power gains for U44 in a versioned extension.
4. Verify constant-speed direct travel against distance divided by sound
   speed, reflected travel against image geometry and a stratified path
   against an independently computed reference. Check blocked paths and
   moving receivers. Store tolerances with the reference fixtures.

### U44. Validate receiver and energy behavior

1. Combine delayed arrivals, frequency-dependent loss and noise, relative
   motion and causal Doppler compensation. Keep geometric propagation and
   measured replay mutually exclusive where they encode the same delay
   or gain. Check that two known arrivals contribute power only over their
   respective shifted intervals, including a partial overlap. Compare
   tracking enabled and disabled on identical transmissions.
2. Extend [measured replay](../../showcases/oceanphysics/README.md) with
   approach, recession, sudden motion, lost tracking and reacquisition.
   Join transmission, medium and receiver traces by attempt and receiver
   ID. Compare arrival times and retained power against independent
   references. Account for absent arrivals, ineligible receptions, failed
   decodes and successes. At the application sink verify delivered bytes
   and check that failed frames never count as valid deliveries.
   Retain the existing frame-grid replay and its power factor as a control.
   Support unscheduled packet starts and variable durations on the
   deployment path without using future samples for tracking. Check
   synthetic curve predictions against separate waveform holdout data.

   The [packet error rate receiver](../../doc/project/evidence/model/acoustic/per-receiver.md)
   binds the profile to the frame and payload lengths, band, bitrate,
   modulation, encoding and timing. For control and data frames select
   compatible profiles or use specified padding and fragmentation with
   their full airtime and power costs. Reject unsupported combinations.
   Test supported sizes, both sides of each length boundary and a
   mismatched rate. Verify the MAC, radio pair and medium work together
   before using receiver results in U49.
3. Apply the [empirical calibration criteria](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md)
   before fitting. Require matched transmissions, complete outcomes
   including any missed detections, and independent holdout groups. Freeze the decoder,
   bins and split first. If the inventory fails, publish the failed gate,
   retain synthetic calibration and leave measured modem qualification open.

   Before accessing outcomes, independently verify rights, decoder validity
   and physical group independence. If all checks pass, follow the [calibration and holdout procedure](../../showcases/acousticmodems/calibration/README.md).
   Fit on calibration groups only. Compare predictions with held-out
   outcomes using prespecified error limits and uncertainty by independent
   group. Review representativeness before making field claims.
   The current reader requires stationary additive white Gaussian noise.
   Keep field multipath data in a separate profile with explicit applicability
   checks. Before enabling it, test a compatible receiver, rejected mismatches
   and agreement with offline lookup across the supported range. A screening
   pass or a diagnostic score alone cannot qualify a modem.
4. Integrate modem state power, sensing, propulsion, hotel load and charger
   losses. Test idle, sleep, failed attempts, interrupted charge, taper,
   full storage and depletion. For each vehicle reconcile initial storage
   plus accepted DC energy with final storage, loads and internal losses.
   Separately reconcile dock output with accepted DC energy, conversion
   losses and rejected energy. Declare rounding tolerances. Count each
   radio draw and transfer loss once, including at the scoring cutoff.

## Phase 13 — Navigate from observations

### U45. Produce positioning and motion observations

1. Extend [ranging](../../src/ardora/applications/ranging) with timestamps,
   turnaround, propagation uncertainty and clock quality. Separate surveyed
   anchor positions from unknown vehicle positions. Derive observations
   from received probes and replies. Test clock offset, drift, reply delay
   and a lost response. Supply per-element arrival times and relative
   phases through a separate array observation model. Summed tap powers
   alone cannot supply USBL phase differences.
2. Add long-baseline (LBL) ranges from separated anchors, short-baseline
   (SBL) arrival differences at a local array and ultra-short-baseline
   (USBL) bearings from a compact array. Specify array orientation, phase
   ambiguity and sound-speed assumptions. Pair each with a known geometric
   solution and an ambiguous or degenerate case.
3. Add a Doppler velocity log (DVL), inertial sensors and a depth sensor.
   Record body and world frames, sampling rates, bias, noise, latency and
   validity. Exercise lost bottom lock, current-induced drift and a missing
   depth reading. Use synthetic sensor parameters until supported by evidence.

### U46. Estimate position and communicate uncertainty

1. Implement a timestamped position, velocity, attitude and bias estimator.
   Start with dead reckoning, add DVL and depth, then acoustic observations.
   Specify how delayed, correlated and out-of-order fixes are handled.
2. Share position estimates, covariance, age and observation provenance over
   the packet path. Reject stale or repeated information and avoid counting
   a peer's relayed copy of the vehicle's own fix as independent evidence.
3. Restrict simulator truth to the physical model and scorer. Test this by
   changing hidden truth while replaying identical controller inputs. Require
   identical control decisions. Compare exact, noisy, outage and recovery
   runs on the same prescribed trajectory and random streams. Allow
   trajectories to diverge in the later closed-loop trials.
4. Report horizontal and vertical errors, 95th-percentile error, empirical
   coverage of predicted uncertainty regions, fix availability and time to
   recover. Withhold an unsafe docking fix when geometry or uncertainty
   violates the configured approach limits. Record the rejection reason.
   Before trials, derive position, age and confidence limits from the berth
   capture envelope. Require the exact case to recover the known position
   within numerical tolerance and the ambiguous case to deny clearance.
   Require clearance for a valid aligned approach inside all limits.
   Check actual capture and false clearances independently of the filter.

## Phase 14 — Close the mission control loop

### U47. Allocate tasks and replan under failures

1. Generalize the fixed four-sector dispatcher to configurable instruments,
   vehicles, gateways and docks. Remove implicit ownership by array index.
   Extend the [fleet network](../../showcases/observatoryfleet/ObservatoryFleet.ned),
   site indexing, field model, fault schedule, scoring and checker together.
   Derive expected counts from the manifest. Retain the original centralized
   policy and its fixed-size checker for phase 10 reproduction.
2. Reuse [fleet auctions](../../showcases/maritimecooperation/FLEET-AUTONOMY.md).
   The [existing task application](../../src/ardora/applications/underwatercooperation/CooperativeFleetTaskApp.cc)
   uses 3–6 vehicles, three tasks and a complete roster. Extend its bid
   format and solver for eight vehicles and variable task batches. Use
   U46 estimates in place of exact mobility coordinates. Deliver bids over
   a U42 pairing that supports group delivery. Include expected report
   age, travel, return reserve, contact opportunity,
   positioning quality and berth availability in each bid. Log the inputs
   and reason for every assignment, refusal and reassignment. Carry bids,
   awards, leases, acknowledgments and dock updates over the selected
   transport. Restrict direct simulation events to local actions, the
   physical environment and scoring. Keep ideal control as a labeled test.
3. Give tasks an epoch, owner and expiring lease. Define deterministic ties,
   authority during partitions and reconciliation after reconnect.
   Bound waiting for missing bids. Version the active roster, expire
   failed participants and test progress with one of eight AUVs offline.
   Test a lost award, stale completion and two simultaneous
   claimants. Preserve redundant work as a cost and count completion once.
4. Compare fixed, centralized recovery and distributed policies under matched
   faults. Measure missed tasks, duplicate effort, control overhead, minimum
   separation, reserve violations and successful returns.

### U48. Coordinate sensing and charging

1. Compare periodic, threshold-triggered and energy-aware sampling. Include
   the energy cost of monitoring between reports. Use local measurements
   and received feedback only. Add hysteresis and a maximum reporting gap.
2. Extend [shared docking](../../showcases/maritimecooperation/ENERGY-SHARED-DOCK.md)
   to multiple stations with approach, reservation, alignment, confirmed
   contact, charge, release and abort. Never supply power before confirmation
   or after loss of contact. Reconcile energy at both ends.
3. Test two vehicles arriving together, a stale grant, blocked approach,
   failed charger and loss of navigation during final approach. Require
   exclusive berth occupancy, bounded retries and a logged diversion,
   wait or abort when a return is infeasible. A lease timeout revokes
   permission but cannot establish physical clearance. Add a berth
   occupancy observation independent of vehicle messages. Hold the berth
   when occupied or unknown. Stop a vehicle in the berth past expiry,
   lose its release and require no second approach or energy transfer.
   After confirmed clearance, require the next eligible vehicle to dock,
   receive energy and depart. Check actual positions and power traces.
4. Cross sampling policies with recovery enabled and disabled. Measure event
   recall, false alarms, warning latency, map error, depletion and mission
   completion separately. Retain the no-event and complete-blackout cases.

## Phase 15 — Deliver Autonomous Underwater Observatory III

### U49. Integrate the coastal deployment

1. Progress from the U41 path to two collectors and two gateways, then
   32, 128, 256 and 512 instruments. The flagship uses eight AUVs, at least
   two gateways and at least two charging stations. Publish the actual
   site map, track constraints, observation periods and outage timeline.
   Replay a documented coastal observation series with its actual spatial
   and temporal coverage. Keep the constructed 30-day field, injected
   events and synthetic site values separately labeled. Use known truth
   for full-grid scoring and withheld stations for measured comparisons.
2. Reuse the [three underwater bearers](../../showcases/underwateroptical/THREE-BEARER.md).
   Exercise acoustic reach, aligned optical offload and short-range magnetic
   induction. Test misalignment, obstruction and departure during transfer.
   Preserve identity across fallback and reassembly. Extend the
   [gateway](../../src/ardora/applications/maritimevde/MarineMultiBearerGateway.cc)
   and [shore sink](../../src/ardora/applications/maritime/MarineObservationSink.cc)
   beyond source and sequence correlation. Include the epoch in receipt,
   deduplication and acknowledgment keys and bind attempt-specific replies
   to the right transaction. Overlap two epochs with the same sequence,
   fail over and inject a stale acknowledgment. Require both observations
   accepted exactly once at shore and no premature completion of the
   new attempt.

   Separately retry the same observation on a second bearer. Delay the
   first acknowledgment until the retry is outstanding. Verify that the
   first reply cannot acknowledge the second attempt, then deliver the
   matching reply. Require one unique observation, a duplicate and no
   conflict. Change one payload byte under the same identity and require
   a conflict with no positive acknowledgment. Exercise both individual
   and batched observations.
3. Integrate [terrestrial VDES](../../showcases/maritimegatewayvde/README.md),
   cellular and satellite backhaul. Define a replaceable cellular interface
   and a documented coverage and service model first. Identify any external
   radio dependency separately. Add a packet gateway that queues, transmits
   and acknowledges actual records over the cellular path. Verify coverage
   loss during a transfer. Require a satellite-to-ground hop and shore
   receipt. Require actual record packets at each hop of the packet study.
   Report where a service model supplies link timing instead of a radio.
   Classify any direct batch shortcut as a separate hybrid configuration.
4. Run each bearer alone, then fail the preferred path with data in flight.
   Test simultaneous outages, store-and-forward expiry and restored service.
   Trace a successful warning and a missed warning from acquisition to the
   shore decision, including every queue and handover.

### U50. Validate scale and publish reproducible evidence

1. **Freeze a workload manifest.** Include topology, identities, offered
   observations, trajectories, environment, faults, seeds, clock settings,
   routes and energy budgets. In open-loop comparisons replay identical
   offers and motion. In closed-loop comparisons pair external conditions
   and let controller decisions change offers and trajectories. Record
   the resulting offers and routes as outputs in closed-loop runs.
2. **Measure scaling.** Profile one hour, one day and 30 days at increasing
   sizes. Predeclare compute and storage budgets. Record runtime, peak
   memory, event count and trace volume. Use bounded tracing and summary
   statistics for long runs. Record the largest
   completed packet case. An aggregate 512-site run cannot close the
   512-site packet milestone. Check that all instrument endpoints exist
   and their scheduled workload is exercised. Reconcile actual offers,
   movement, charging and outages with the manifest and verify the
   nominal end-to-end path before injecting faults. Require a complete
   30-day U49 packet run at flagship scale, with all eight AUVs,
   gateways and docks active as scheduled. If it exceeds budget, record the unmet milestone. A single
   completed run establishes feasibility only.
3. **Calibrate the fast model.** Preserve the phase 10 baseline and fit a
   separate version using packet-level contact capacity, contention, losses,
   retries, delay and energy. Reserve distinct routes, load levels and
   deployment seeds for validation. Freeze coefficients before evaluation.
   Compare this fitted version with the packet model using identical
   controller code, observation formats, scoring and energy boundaries.
   Keep the historical fleet model outside the paired equivalence test.
4. **Compare decisions.** For each scenario start with 20 development
   blocks. Each independent deployment block shares external conditions
   across every policy and both models. Use separate random streams keyed
   by process and event so extra transmissions cannot shift the weather
   or faults. Keep correlated records and repeated views of one deployment
   together. Define the population to which seed variation applies.
   Use development data to plan precision and cost, then freeze a separate
   holdout of at least 30 blocks before viewing any holdout results.
   Require all scheduled runs. Retry technical failures with unchanged
   inputs, retain modeled failures and mark incomplete comparisons unresolved.

   Estimate mean paired differences. Resample complete blocks together
   across policies and models. For simultaneous nominal 95% coverage,
   predeclare the family of scenario, metric and policy contrasts and use
   two-sided percentile bootstrap intervals with tail probability
   0.025 divided by the family size. Freeze the seed and enough draws for
   at least 100 expected replicates per tail. Test coverage on synthetic
   deployments including rare outages before use. If coverage is inadequate,
   outcomes are too sparse under a predeclared rule, or differences have
   zero sample variance, report inconclusive evidence. Never infer stochastic
   equivalence from an all-zero bootstrap. Keep deterministic checks separate.
5. **Apply proposed acceptance margins.** For each scenario and policy,
   require the entire interval for fast minus packet results to lie within
   ±3 percentage points for event recall, delivery, fresh coverage and
   fraction of instruments depleted, ±0.1 °C for map root mean square
   error and ±10% for relative energy per unique delivery. For the latter,
   divide each within-block difference by the packet value before averaging.
   Withhold that claim for the scenario if either model delivers nothing
   in any required block or the reference energy per delivery is zero.
   If a metric is undefined in any required block, withhold its paired
   comparison and affected rankings for that scenario. Never drop blocks
   to complete a pair. Retain all other defined outcomes.

   For each predeclared policy pair, estimate the within-model policy
   difference on the same blocks. A ranking agrees only when both intervals
   exclude zero in the same direction. Opposite signs fail. An unresolved
   sign leaves the ranking open. Do not select an overall winner without
   a predefined objective and trade-off limits. Restrict conclusions to
   the tested sizes, loads, routes and horizons. Report each failed,
   undefined or unresolved gate separately.
6. **Package the results.** Extend the [maritime runner](../../tests/maritime/README.md)
   and [research catalogue](../../tests/maritime/research.md). Save expected
   and completed run inventories, source and library hashes, input provenance,
   per-seed tables, uncertainty calculations and a regeneration command.
   Add a small deterministic release/debug campaign to CI. Archive long
   studies separately and verify a clean rerun against the published data.
7. **Build the walkthrough.** Deliver an interactive coastal map, selectable
   policy and seed comparisons, packet timelines, a navigation uncertainty
   diagram, charging histories and two narrated failure analyses. Use Fusion
   style and reset the Qt palette to Fusion colors for every Qtenv capture
   and recording. Verify rendered pages, playback, links and offline data.

## Common verification and release decisions

* Use the same half-open interval from zero to the horizon for acquisition
  and scoring. Accrue continuous loads through the endpoint. Count each
  generated identity once as delivered, still pending, expired or dropped.
  Delivery takes precedence over leftover copies. Pending includes stored
  and in-flight copies. If all copies failed, use the last terminal reason
  with a deterministic tie rule. Reconcile attempts, tasks and physical
  copies separately. Check a frame exactly at cutoff.
* Delivery is unique valid shore receipts divided by generated observations.
  Energy per delivery includes sensor and vehicle loads plus charging
  losses in the new study. Preserve the earlier load-only measure for
  phase 10 comparisons. Report total load and shore and gateway energy
  separately. Report the fraction of initial instruments depleted at the horizon
  and censor time to first depletion when none fail.
* Freeze the warning detector, spatial and temporal matching windows,
  freshness bound and duplicate rule. Generate alerts from shore inputs
  alone. Use ground truth only to score them after generation. A warning
  before onset cannot count as detecting that event. Match warnings to
  episodes one to one using a fixed tie rule. Divide matched episodes by all scheduled
  episodes for recall. Report unmatched warnings per deployment day and
  latency conditional on detection. Recall is undefined without episodes,
  delivery without generated records and latency without detections. Do not
  silently discard those blocks or assign a perfect score.
* Score the latest valid acquisition on a common site-time grid. Count
  missing, stale and time-ambiguous estimates as uncovered. At each
  score time use only observations already received by shore. Break
  equal-time ties by processing complete receipts before scoring, subject
  to the exclusive horizon. Compute fresh coverage over all planned
  site-time cells, including sites that have gone offline. A reading
  acquired at hour 1 and received at hour 4 cannot change the hour 2
  score. Use a predeclared background estimate until a valid reading
  arrives. Retain the last estimate when it goes stale for full-grid
  error. Report error on observed cells separately. Check an older reading arriving last.
* For every package, submit the implementation, a positive control, an
  adverse control, a check that detects a deliberately altered result and
  a short report of what the evidence supports. Compare release and debug
  outcomes with explicit numerical tolerances. Review regressions against
  the frozen baseline before integrating the next dependent package.
* Keep separate decisions for packet implementation, empirical modem
  qualification, navigation accuracy, scale and fast-model validity. A
  failed empirical gate limits field claims. A failed scale or equivalence
  gate limits deployment claims. Preserve the working smaller experiments.
