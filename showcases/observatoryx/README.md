# Observatory X · Can delayed reports silence a warning?

A buoy receives two high readings from neighbouring sites and forwards
both. In the next frame the same instruments report high again. If the
second batch gets to shore first, the detector has seen only one frame
when it makes its decision. By the time the first batch arrives, its
readings are older than the ones on file. The detector never goes back
to reconsider its decision.

[Observatory IX](../observatoryix/README.md) always delivered the records
in order. X runs the same calendars through a [packet network](WarningSector.ned)
with three live shore detectors. It first reproduces IX with five-minute
delivery, then introduces delays after admission. The [results](../../audit/ocean/x/README.md)
show how much warning performance can change even with identical packet
delivery counts and energy costs.

## Follow one packet

The [runner](study.py) generates high readings for one 8 × 8 sector using IX's
30-day generator. A patch covers two or four instruments for three
20-minute frames. Each day a second pair also flags twice due to bias,
either 60 minutes apart or in consecutive frames. Overlapping flags
produce one packet opportunity. Only the scorer knows the real patch.

1. The [sector source](WarningSector.cc) offers each flag on its site's
   own link, charging 1.5 mJ against a daily radio allowance of 3 or
   9 mJ. The sensing schedule is fixed, so the runner adds IX's 2.1 mJ
   per sample for all 64 sites and all 2,160 frames separately.
2. Sending 120 bytes at 16 bit/s occupies the OMNeT++ data rate channel
   for one minute. IX's indexed loss draw sets the packet error rate to
   zero or one for that transmission. A quarter of opportunities fail
   in expectation, either independently or together for an entire frame.
   The receiver discards packets marked corrupt. Each still costs energy.
3. For simultaneous arrivals the source schedules sends in IX's indexed
   priority order. The gateway admits the first 2 or 64 valid packets per
   frame and discards any excess. Each admitted packet takes another four
   minutes to reach shore. In the variable case the gateway also holds
   every admitted packet in a frame for 25 minutes with probability 1/8
   or 45 minutes with probability 1/8. Otherwise it forwards immediately.
   A separate draw indexed by seed and frame determines this hold.
4. Each shore arrival updates three independent detector states. A pair
   needs one neighbouring site, a triple needs two, and adaptive accepts
   a pair only if both flagged this frame and the previous one. All
   witnesses must still be within 40 minutes of acquisition. After a
   warning each rule waits 120 minutes before it can warn again.

These link settings reproduce and perturb IX's arrival times. They are
synthetic sensitivity choices. The probe uses OMNeT++ packets and
channels without an acoustic PHY, a shared-medium MAC, retransmissions
or a battery model. The delayed path can reorder batches because it has
no FIFO constraint. Neither its delay distribution nor the channel error
states represent measured deployment conditions.

## Reproduce the comparison

Use a Git checkout with the [release build](../../README.md#build-and-run-on-linux)
of ARDORA, INET 4.8.0 and OMNeT++ 6.5.0 on Linux. Activate those
environments in the usual order. From the ARDORA root run the following
with Python 3.14.4 and a C++17-capable g++ to match the recorded study.
The script compiles the probe only in the new output directory.

~~~bash
set -e
work=$(mktemp -d)
study=showcases/observatoryx
python3 "$study/test_study.py"
python3 "$study/study.py" "$work/smoke"
python3 "$study/study.py" "$work/full" --full
cmp "$work/full/report/prompt.csv" audit/ocean/ix/holdout/pairs.csv
python3 "$study/compare.py" "$work/full/report/prompt.csv" \
    "$work/full/report/variable.csv" > "$work/full/report/timing.csv"
for file in controls.csv variable.csv summary.json manifest.json timing.csv; do
    cmp "$work/full/report/$file" "audit/ocean/x/$file"
done
~~~

The short run uses seed 899. The full comparison reuses IX's 40
calendars, seeds 9001–9040. Within a calendar, all 16 combinations of
loss dependence, bias spacing, gateway capacity and radio allowance
run with both timings. Seven controls precede each panel. Reusing the
calendars tests sensitivity to timing on known cases and supplies no
new independent deployments.

The runner retains the generated INI, build and library identities,
Cmdenv log and a map from scenario to numbered directory in
`runs.json`. In each directory, `input.txt` lists acquisition frame, site,
channel error state and hold in minutes. Compare the counters in
`run.sca` with `shore.txt`, which interleaves ordered packet arrivals
and warnings. A receipt gives minute, site and acquisition frame. A
warning gives rule, minute, reason and the selected site/frame pairs.
Runs 27 and 28 reproduce the paired example in the results. To replay
the delayed case without changing the saved evidence, keep the same
activated environment and the previous command's `work` variable.

~~~bash
mkdir -p "$work/replay/28"
cp "$work/full/study.ini" "$work/replay/"
cp "$work/full/28/input.txt" "$work/replay/28/"
(
    cd "$work/replay"
    ardora --release -l "$work/full/WarningSector" -u Cmdenv \
        -f study.ini -c PacketStudy -r 28
)
cmp "$work/full/28/shore.txt" "$work/replay/28/shore.txt"
~~~

Before scoring, the runner checks completion at 30 days, scalar identity,
the packet ledger, and every arrival against the IX transport
calculation with the specified hold added. It checks each warning,
including the selected witnesses, against [VIII's decoder](../observatoryviii/decisions.py).
The prompt CSV must match IX byte for byte. The variable CSV adds
`age30` and `age50` for counts at those ages in minutes, and `overtaken`
for records received after a newer flag from the same site. A late
record may appear in both an age count and the overtaken count.

The [paired comparison](compare.py) matches calendars, flags, packet
counts and energy ledgers before counting detections lost or gained on
the same day. In `timing.csv`, positive `mean_error_change` means more
errors per deployment under variable timing. Packet counts repeat for
each rule because all three detectors observe the same packets.
