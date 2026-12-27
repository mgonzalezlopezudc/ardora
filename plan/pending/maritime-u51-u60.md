# Observatory IV — autonomy and validation over 90 days

Decide whether an energy budget can preserve fresh temperature maps across
a 90-day synthetic deployment. Keep a separate decision for traffic safety,
native protocol delivery and empirical modem qualification. Use the
[Observatory III record](../../audit/ocean/iii/README.md) for regression,
since it found early depletion, close passes and undercoverage on rare events.

## Phase 16 — consolidate the earlier work

1. **U51. Review and preserve.** Independently inspect U41–50 source,
   effective inputs, claims and CI. Reproduce the 739-run archive, 13 paths
   and negative controls. Check both library modes, disclosure of service
   abstractions and the integrity of the earlier snapshot. Fix actionable
   findings and retest. Keep unrelated work out of the programme commits.
2. **U52. Make the evidence repeatable.** Expose compact checks in CI,
   maintain the catalogue and provide a fresh-directory reproduction
   command. Record local and hosted results separately. Push reviewed
   programme changes to the existing branch without rewriting history.

## Phase 17 — energy autonomy

3. **U53. Budget every joule.** Keep the same 512 source identities and
   initial 92–114 J distribution. Integrate sleeping, sensing, transmitting,
   harvested input, capacity fade, shutdown and restart through the exclusive
   cutoff. Exercise zero harvest, spill, depletion, recovery and invalid
   inputs. Reconcile sources, sinks and storage independently.
4. **U54. Act on local reserves.** Compare passive storage, harvesting
   alone and harvesting with adaptive duty cycles, relay selection by
   projected lifetime and predictive dock charging. Use local measurements
   and aged advertisements. Deny a stale or exhausted relay. Check
   propulsion reserve before departure and prohibit overlapping berth
   service. Account for missed tasks and rejected supply.

## Phase 18 — safe motion

5. **U55. Plan tracks.** Keep the E4CO east, south, depth convention.
   Validate bathymetry, vehicle clearance over continuous piecewise-linear
   motion, bounded current, uncertainty allowance, and shared approach
   times. Test crossing, head-on, endpoint and stationary encounters.
6. **U56. Recover safely.** Coordinate departure and waiting among eight
   vehicles serving eight sectors and two berths. Hold or divert on lost
   navigation, excessive current or unsafe return. Verify emergency paths,
   their energy costs and a return to service. Limits apply only to the
   tested point trajectories and declared uncertainty envelopes.

## Phase 19 — native integration

7. **U57. Exercise a full collection window.** Connect the native acoustic
   MAC and forwarding service, navigation and observation decoding. Start
   with a small deterministic fixture and exercise 512 instruments over
   explicit domains, eight vehicles and two gateways. Check delivery at
   shore by identity and original bytes, control failures and address reuse.
8. **U58. Bind the experiments.** Export per-source native results for
   replay. Check independent decoding, malformed or missing rows and loss
   handling. Identify which segments run native radios and which use
   scheduled service. Repeating one measured simulation window is a hybrid
   sensitivity study. It cannot establish 90 days of native packet operation.

## Phase 20 — qualification

9. **U59. Test evidence quality.** Apply the existing
   [field qualification gate](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md)
   before fitting. With insufficient independent groups retain synthetic
   calibration and record the blocking evidence. Exercise a complete
   synthetic inventory, missed detections and invalid holdout splits.
   Use bounded simultaneous intervals for paired deployment means and
   exact binomial intervals for independent rare-event trials. Test
   coverage on known populations, including zero observed outages.
10. **U60. Freeze and run.** Use 30 paired, independent deployment seeds
    700–729, three policies, 90 days, 512 instruments, eight vehicles,
    two berths and two gateways. Repeat the 30-day constructed environment
    where necessary and label reuse. Apply identical external draws within
    each block. For the two adjacent policy differences on fresh coverage,
    event recall and final offline fraction, use simultaneous 95% bounds
    across six contrasts. Do not rank undefined or unresolved outcomes.
    Use a fixed 20-minute grid and four-hour freshness bound with an
    exclusive horizon. Publish offers, receipts, mission completion,
    outage, energy, minimum clearance, input hashes and costs. Run a
    separate independent recomputation, mutate evidence to test the
    checker and archive the complete inventory. Do not choose an overall
    winner or extrapolate to field operation.

## Frozen controls and decision rules

* The independent Python application peer writes a 36-byte reading for
  native transmission and decodes received C++ bytes. Require exact agreement
  on source, epoch, sequence, nanoseconds, mapping and temperature. Reject
  a malformed record. Limit interoperability to this local wire contract.
* For every wave replay the native contact opportunity and delay for each
  site. Only a powered site can offer a record. Retain the native failure
  mask and superimpose indexed service failures. Model two alternate relay
  energy budgets at each sector. Their selection affects reachability
  and power, without inferring MAC behavior at changed offered loads.
* Define passive, harvest and managed in this order. Compare harvest minus
  passive and managed minus harvest on the same seeds. Count a source
  unable to power sampling as offline, excluding deliberate duty-cycle
  sleep. Only the forcing repeats at days 30 and 60. Test both seams,
  continuous state, and exclusion of a sample or receipt at day 90.
  Require centre separation of at least 2 m plus both 0.15 m allowances.
  Keep a 12 kJ vehicle reserve and hold an infeasible sortie.
* The rare event is a complete deployment-wide backhaul interruption in
  a prespecified wave, triggered independently with probability 0.02 once
  per seed. Count one trial per deployment, sharing the event across
  policies. Report a two-sided 95% Clopper–Pearson interval including
  zero successes. Check exact coverage by enumerating all 31 counts,
  and test the paired bounds against constructed bounded differences.
* Recompute scores independently from timestamped offers, deliveries and
  supply and demand records for a full reference deployment. Keep summaries
  for every run. Compare identity counts, balances, freshness, alerts and
  horizon censoring before pooling. A zero-delivery simulated deployment
  stays in the inventory.

### Pre-run parameters

A one-seed pilot outside the study (699) with 36 µW normal input never
triggered conservation. For the paired study use 31 µW after conversion
and 4 µW on days 18–20 of each zero-based 30-day cycle. Below 45% of
usable capacity the managed controller alternates active and sleeping
waves, with 14 µW background demand. The other modes draw 36 µW.
All cells lose 0.1% of original capacity per day. Model one three-hourly
offer per awake powered site and a one-hour warm event at the daily
indexed onset. Inject a single emergency each cycle in wave 81. Use
wave 362 for the possible deployment-wide interruption. Apply the
same 3% additional erasure draws in each policy. Freeze the 90-day
inventory before viewing study results.

See the [implementation and results](../../audit/ocean/iv/README.md)
for the scope of validation and remaining field evidence gap.
