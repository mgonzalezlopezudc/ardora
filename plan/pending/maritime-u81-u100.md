# Observatory VII — adaptive underwater sensing and communication

Can an earlier observation save a missed warning without displacing another
report or consuming the reserve needed for tomorrow? Start with the
[VI replay](../../audit/ocean/vi/detection/README.md) at commit 5b653fae.
Use [VI](maritime-u71-u80.md) scene coordinates, event times, attribution,
cold starts and end-of-run cutoff for the paired comparison. Record any
change in these choices as a separate experiment.

## VII-A · Observe and decide

1. **U81.** Join observations by deployment, site and acquisition slot,
   preserving the identity through retries, vehicle collection, bundle
   delivery and warning selection. Keep the hidden patch out of decision
   code. Trace energy and time at each boundary.
2. **U82.** Reproduce the 2,125 hits and account for all 795 misses over
   seeds 900–907. Separate missing witnesses, availability, access, transport,
   classification and suppression. Check interventions individually.
   A chain of necessary conditions is not a causal decomposition.
3. **U83.** Add a paid sentinel, hysteresis, escalation, confirmation,
   active and recovery timers. Compare 5-minute confirmation against
   20-minute inspections and a 120-minute nominal background cadence.
   Specify what varies within the 20-minute environmental frame.
4. **U84.** Bound cooperative wake requests to adjacent sites. Count
   attempts, suppressed duplicates, reception, energy and added traffic.
   Exercise outages, expiration, low battery and simultaneous requests.
5. **U85.** Compare moving mean, median, median absolute deviation,
   cumulative sum, Page–Hinkley, slope and adaptive threshold on common
   measurements. Include warm-up, clipping, drift and isolated spikes.
6. **U86.** Keep local confidence, collector corroboration and shore
   decisions distinct. Exercise temperature, salinity, oxygen, turbidity,
   pH and conductivity and characterize uncertainty on synthetic controls.

## VII-B · Transport and propagation

7. **U87.** Distinguish the five traffic classes from experiment policy
   labels. Test deadlines 5, 15, 30, 360 and 1,440 minutes at minute
   resolution. Bound retries, duplicates and starvation. Specify annual
   service granularity separately.
8. **U88.** Compare acoustic, fixed mixed, minimum-energy, minimum-delay
   and adaptive bearer decisions on matched contacts. Include probe costs,
   failed attempts, range, alignment, urgency, queue and future access.
9. **U89.** Inventory the primary sources and existing native profiles
   for T-Lohi, DACAP, Slotted FAMA, UWAN-MAC, R-MAC, ALOHA and TDMA.
   Implement missing mechanisms in reusable modules. Document the layer,
   variant, omissions and tests before making any conformance claim.
10. **U90.** Run native comparison controls for load, propagation delay,
    hidden nodes, near–far, motion, synchrony, retry, fairness, energy and
    deadlines. Use delivered identities and common endpoints.
11. **U91.** Exercise depth, motion, multipath, delay spread, Doppler,
    surface, bottom, frequency and noise. Contrast line of sight, extinction
    and coil orientation at short range. Keep solver outputs separate
    from synthetic perturbations.
12. **U92.** Ingest measured attempts with provenance and disjoint
    acquisition groups. Report holdout error only with sufficient eligible
    measurements per bin under the existing IV calibration gate. Missing
    data blocks field qualification.

## VII-C · Mobility, energy and interoperability

13. **U93.** React to received observations, enforce transit times, charge
    maneuvers and propulsion, bound detours and return to base. Record
    inspection, investigation, rendezvous and interruption decisions.
14. **U94.** Exercise sector reassignment, loss, handover, tracking,
    localization and workload balance across collectors and gateways.
    Check vehicle identities and exclude impossible contacts.
15. **U95.** Account for stored energy, harvested input, conversion,
    leakage, resistance, startup, processing, pointing, aging, temperature,
    curtailment and external service. Verify conservation and restart.
16. **U96.** Compare fixed, reactive, forecast, finite-horizon, neutral
    and reserved-energy schedules. Separate maintenance and harvest
    interventions. Record every visit and any lost coverage.
17. **U97.** Verify JANUS, ISO/IEC 30140, 30142 and 30143, NMEA 0183
    and 2000, SensorThings and Observations and Measurements scope.
    Map supported requirements to fixtures and record source gaps.
18. **U98.** Check observation identity through native underwater ingress,
    gateway and shore. Exercise BPv7, BPSec, LTP, TCPCLv4, planned contacts,
    fragmentation, restart, reports and VDES/satellite failover. Distinguish
    independent fixtures from a single through-path.

## VII-D · Evaluation and communication

19. **U99.** Run 16/1 for a day, 128/4 for a week, 512/8 for 90 days,
    2,048/32 for a year and scale checks at 8,192/128 and 32,768/512 for
    a year. State any independent district partitioning. Keep native
    validation separate from reduced service estimates. Vary failures,
    long outages, weather, event concurrency and fleet loss.
20. **U100.** Publish a local guide, source and outcome fingerprints,
    independently checked tables, offline comparison, animated trace,
    video and Qtenv replay with Fusion theme and Fusion palette. Label
    replayed observations, illustrative motion and simulation time.

### Comparisons and decisions

Run P0 fixed 17 °C and P1 local moving baseline on VI managed mixed
transport. Add sampling (P2), cooperation (P3), distributed decisions
(P4), priority (P5), bearer choice (P6), vehicle control (P7), energy
control (P8) and integrated stress handling (P9). Use the same event
stream within a seed. Freeze policy choices before evaluating new seeds
1000–1007. Report paired differences across eight annual deployments
for P9 versus P1 with a fixed-look approximate 95% Student interval.
Report historic seed contrasts as exploratory. Use independent scoring
on retained receipts and verify counts, matched inputs and energy before
pooling. Preserve failed controls.

Research targets are 95% recall, at most 10 unmatched warnings per
2,920 events, 95% fresh site checks, at most 0.1% powerless checks,
four visits per deployment, 30-minute 95th percentile latency among
detected events and at most one percentage point recall half-width.
Report failures and undefined metrics. Gate capacity or standards
claims on direct evidence. Review the plan before implementation,
then review each release's evidence and outstanding limitations.

### Review decisions and exploratory follow-up

* The annual queue serves at minute 15. Shore scores at slot end. Use separate minute-resolution
  trigger and queue tests to resolve shorter intervals. Preserve the
  original 40-minute freshness bound for primary warning comparisons.
* A discarded pilot let a collector consult a newer untransmitted
  neighbor reading on retry. Freeze only the corrected implementation,
  which requires two received flags from the same acquisition slot.
  Keep maintenance and energy comparisons across days 80–159.
* The first six P9 historical runs produced 13–23 unmatched warnings each.
  Before reading the new annual seeds, add one exploratory downstream
  test. Reuse unchanged P9 high readings and require two distinct adjacent
  peers of the trigger instead of one. Select the first eligible peers
  in site order and credit any selected witness inside the patch.
  Compare hits lost and gained, additional delay, unsupported warnings
  and repeats. Keep P9 and its primary paired interval unchanged.

## Implementation record

Follow the [study guide](../../showcases/observatoryvii/README.md)
and [evaluation](../../audit/ocean/vii/README.md) to reproduce the
four releases. The archive separates annual reduced-model comparisons,
instrumented VI attribution, short controlled experiments and native
packet tests. The precision target and primary warning-count target
were missed. The three-witness follow-up uses frozen P9 receipts.

The [MAC coverage](../../showcases/observatoryvii/mac/README.md)
describes the protocol subsets. The [gateway matrix](../../audit/ocean/vii/gateway/README.md)
records the paths tested and unavailable standards clauses. Measured
calibration, third-party interoperability, full MAC variants and one
shared regional network remain unverified. Keep these questions open
when interpreting the synthetic results.
