# ARDORA development after v0.1.0

Start from [507128a0](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0).
Keep the v0.1.0 results reproducible while extending the model. For each
change, rerun the previous scenario before adding the new one and explain
any difference in packet history. All proposed sweeps below are design
choices. Measurements from the reference experiments are identified explicitly.

## Implementation record

The [v0.1.0 release](../../RELEASES.md) remains the reference. The
following changes belong to the development tree. The design and
acceptance criteria below explain how to reproduce the comparisons.

| Phase | Result | Scope |
|---|---|---|
| [N · Private blocks](../../doc/project/evidence/protocol/bpv7/fragment-reassembly.md) | The relay can split eligible whole bundles and fragments and the destination accounts for retained private blocks. | Opaque types 192–255 with supported CRCs. Secured fragments remain excluded. |
| [O · Staggered passes](../../audit/coexistence/passes/README.md) | At an 18 s offset full-power sharing confirmed 12 of 12 requests while losing 20 of 192 terrestrial messages on held-out tracks. | The 6 dB controls had no data bursts. |
| [P · Acoustic transfer](../../audit/ocean/deployment/transfer.md) | Previous state improved pooled error across sites while worsening error on available targets in the sea deployment. | [Receiver qualification](../../audit/ocean/calibration/field-availability.md) found insufficient matched observations for a JANUS v4 fit. |
| [Q · Adaptive waiting](../../audit/ocean/xiv/README.md) | A recovering coast gave a warning in 22.706 s instead of 36 s. | Four policies on 15 synthetic scenarios. Common outages still suppress warnings. |
| [R · Fleet load](../../audit/performance/fleet/README.md) | Event counts and delivered records agreed across eight workloads. | Wall-time alerts warrant paired repeats before setting a CI limit. |
| [S · Race to shore](../../showcases/warningreplay/README.md) | Compare four policies and follow any of six readings through recovery or permanent outage. | Motion is schematic. The AIS trace is independent. |

## N · Which bundles survive fragmentation?

Start with B19 in [the phase G assessment](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/audit/phase-g/README.md).
The v0.1.0 receiver rejects fragments carrying private extension blocks.
Trace how BundleEncoding, BundleStore and BundleProtocolAgent represent
block numbers, CRCs, ordering and fragment offsets. Map each proposed
behavior to the local RFC 9171 clauses before changing the decoder.

1. Keep the existing plain-fragment control and add independent wire examples
   for a replicated private block and a first-fragment-only block.
2. Test the boundaries with out-of-order delivery, duplicate and overlapping
   ranges, conflicting metadata, bad CRCs, expired storage and refragmentation.
   Check the bytes on each outgoing link and the number of application deliveries.
3. Implement the supported subset and update the advertised profile. Require
   one complete delivery and accounting for every retained byte in positive
   cases. Document the refusal or discard reason in each negative case.
   Run the bundle unit suite and DTN protocol tests in both modes, then the
   gateway recovery scenario. Preserve unsupported security profiles.

## O · Which vessel pays for shared spectrum?

The [overlap experiment](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/audit/coexistence/overlap/README.md)
synchronizes two stations. The constellation showcase separates passes.
Use both as endpoint controls. Introduce staggered pass starts first, followed
by orbital tracks with documented epoch and coordinate conversion. Verify
slant range, propagation delay and horizon crossings independently.

For each offered workload compare fixed, split-power, exclusive and predictive
policies. Include an unmonitored vessel, isolate channel acquisition from
data loss and retain the default 6 dB threshold control. Report the worst
vessel's loss, per-vessel fairness, confirmations, charged delay and RF
energy. Select policies on training passes and reserve whole tracks for
testing. A pass with no data bursts cannot demonstrate safe sharing.

## P · Which acoustic predictions transfer?

Keep [availability forecasting](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/audit/ocean/deployment/README.md)
separate from [JANUS calibration](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/audit/ocean/calibration/janus-field.md).
Compare pooled, link-specific and previous-state forecasts at matched target
times, leaving entire deployments out for the transfer test. Record
performance by directed link and time block, including rare available epochs.

Before fitting any receiver curve, require compatible v4 waveforms, confirmed
offers, synchronized listening intervals, matched failures and independent
receive measurements. Apply the existing holdout and uncertainty rules.
Keep the existing receiver parameters when those requirements are unmet.
This data dependency need not delay the synthetic routing experiments.

## Q · When should the buoy wait?

Build Observatory XIV alongside [XIII](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0/showcases/observatoryxiii).
First reproduce the six-reading coastal recovery example. Waiting yielded
a warning after 17.773 s, compared with 36 s using all ready paths.
Permanent coastal loss reverses the value of waiting.

Compare the existing policy, coast-only, bounded waiting and a policy using
observed queue age, remaining energy and past service availability. Keep
future outage schedules hidden from the controller. Pair independent and
common-cause outages with equal marginal downtime. Include stale reports,
no recovery, exhausted energy and delayed collector contact. Measure
warning probability alongside conditional delay, freshness, duplicates
and energy by component. Record every choice with the inputs available
at decision time. Require exact agreement with XIII when adaptation is off.

## R · What does the added fidelity cost?

Capture a baseline before changing N or Q. Follow the [performance guide](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/tests/maritime/performance.md).
Separate compilation, simulation and replay. Record worker count, CPU,
build mode, cache state, events, wall time and peak resident memory.
Scale vessel count, queued bundles and concurrent links one at a time,
then test their interaction. Use repeated matched runs and retain raw
samples. Derive regression thresholds from repeatability before enforcing
them in CI. Check event and delivery equivalence whenever optimizing.

## S · Show the cost of each decision

Use the maritime capstone scene and the verified XIV histories. Follow one
reading from underwater sensor to ship, satellite or bundle relay and
shore. Use AIS for vessel context and distinguish it from the warning's
payload path. Synchronize playback by simulation timestamp and expose a
matched comparison between early transmission and waiting. Link received
packets to their original offer IDs and label inferred positions and
unobserved intervals. Test offline playback, keyboard controls, readable
small screens and agreement with the native result tables. Include a case
with no warning so a missing delivery remains visible.

## Implementation sequence and acceptance checks

Begin with a measurement of the unchanged tree for R. Implement N before
changing how the gateway uses bundles. O and the availability analysis in
P can proceed independently on unchanged traffic. Q can use the recorded
link histories while compatible calibration data are unavailable. Repeat
R on the integrated revision before producing the S replay.

| Phase | First change to review | Evidence required before expanding scope |
|---|---|---|
| N | Extend `tests/unit/BundleEncoding_1.test` and `tests/protocol/dtn/BundleReassembly.test` with expected bytes from the clause mapping. | Show the missing positive behavior on the old build. Verify the corrected build in release and debug, including the existing suffix-first overlap and expiry-report cases. |
| O | Add independent pass start times to a separate experiment under `showcases/vdes/`. | Zero offset reproduces the synchronized reference. A nonoverlapping control isolates losses unrelated to simultaneous bursts. Cross-check propagation on at least one independently calculated path per station. |
| P | Add a blocked transfer evaluation alongside `audit/ocean/deployment/acoustic_forecast.py`. | Persist the training and test epoch IDs, verify their separation, and report Brier scores for identical offered pairs. Keep any receiver fit in a separate report. |
| Q | Create `showcases/observatoryxiv/` with the XIII control and one timed coastal recovery. | Compare packet IDs, receipt times and warning state. Change the outage after a decision and check that all preceding choices stay identical. |
| R | Extend `tests/performance.py` reporting alongside the existing analysis benchmarks. | Publish raw timings and configuration identifiers. Demonstrate that comparisons reject incompatible workloads, detect a deliberate slowdown and tolerate comparable repeats. |
| S | Prototype one selectable warning timeline before adding the fleet view. | Regenerate it from a saved simulation. Check that removing an input receipt invalidates the displayed outcome and that the replay opens without network access. |

### Reproduce the starting controls

From a built checkout with the local standards corpus available, run the
following commands. Keep the output directory so later comparisons can
use the same inputs and measurements.

```sh
source ./setenv
work=$(mktemp -d)
echo "$work"
python3 -S audit/reference/replay.py
make benchmark-scripts OUTPUT="$work/scripts.json"
for mode in release debug; do
    MODE="$mode" tests/run-test tests/unit/BundleEncoding_1.test \
        tests/unit/BundleStore_1.test tests/protocol/dtn/BundleReassembly.test
done
make check-overlap MODE=release OUTPUT="$work/overlap"
make check-observatory-xiii MODE=release OUTPUT="$work/xiii"
```

Record the source revision, compiler and dependency versions, machine
configuration and seed list with each new result. Keep the raw traces for
the cases that change a conclusion. A change to a reference outcome needs
an explanation tied to the first differing event before updating a
comparison table. Review the user guide and the compatibility matrix
alongside each new capability.
