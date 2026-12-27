# What can the buoy infer from a missing oxygen report?

At 10 s station 1 may observe a lasting change, a one-second pulse or
a change whose report never reaches the buoy. Compare the three cases
with an identical schedule. The buoy can mark a gap. Only an evaluator
with the sensor log can establish whether the measurement was made.

From the activated ARDORA root with a release build, run

```sh
cd showcases/livingocean
python3 test_quality.py
for name in Oxygen OxygenPulse OxygenGap; do
    out=$(mktemp -d)
    ardora --release -u Cmdenv -c "$name" -r 0 --result-dir="$out" || exit 1
    python3 quality.py "$out/observations.csv" "$out/quality.csv" || exit 1
    echo "$name $out"
    sed -n '11,13p' "$out/quality.csv"
done
```

[quality.py](quality.py) replays the buoy's admitted `ingress0` records
offline. It has no effect on transmissions, power or application decisions.
Rows are ordered by source and acquisition sequence. Preserve the input
capture separately. The output retains the original hex bytes, record
sequence, acquisition sequence, acquisition nanoseconds, arrival seconds,
raw mg/L reading, station identifier and individual flags.

| Release run 0 | Station 1 at seconds 9, 10, 11 (mg/L) | Gap, spike, flat at 10 s | Whole deployment |
| --- | --- | --- | --- |
| Oxygen | 8, 4, 4 | 1, 1, 1 | 123 admissions, no failed spike checks |
| OxygenPulse | 8, 2, 8 | 1, 4, 1 | 123 admissions, three failed spike checks at 10, 20 and 30 s |
| OxygenGap | 8, missing, 4 | 4, 9, 9 | 122 admissions, one missing record |

## What identifies the instrument?

[stations.json](stations.json) binds record source IDs 1–3 to the
`sensor` objects. These use the [OGC SensorML Encoding Standard
23-000](https://docs.ogc.org/is/23-000/23-000.pdf), §§8.5 and 9.4.3,
as a field subset. Each `PhysicalComponent` has a unique `uniqueId`
and one named `Quantity` in `outputs` with a local dissolved oxygen
definition and `uom.code` of `mg/L`. The registry wrapper, source IDs,
thresholds and `positionM` are local. Positions are scene x, y and
upward z in metres relative to the surface origin. The three stations
are 150 m deep. The registry checks this restricted shape and unit.
Full SensorML schema validation and automatic sensor discovery are outside scope.

## When does a flag change?

The profile follows selected tests from the [IOOS QARTOD dissolved
oxygen manual, version 2.0](https://cdn.ioos.noaa.gov/media/2017/12/qartod_dissolved_oxygen_manual.pdf),
printed pages 13, 15 and 17. The local `sitePolicy` values exercise
boundaries on synthetic data. They have no field calibration. Flags
are 1 pass, 2 unevaluated, 3 suspect, 4 fail and 9 missing.

* **Test 1, gap.** Expect one reading per station each second from
  simulation seconds 0 through 40 inclusive. The offline replay has
  one slot per identity, 123 in total. Records may arrive out of
  acquisition order up to two seconds after acquisition, including
  equality. A later arrival keeps its raw bytes with status `late`.
  Once the window closes, a missing or late slot has gap 4 and both
  value flags 9. The 45 s run covers the final deadline. Only use
  complete captures. A truncated capture can mimic missing reports.
* **Test 6, spike.** Compare a value with the mean of its two immediate
  neighbours in acquisition order. A gap on either side or either end
  of the series gives 2. A decision needs at most one more cadence
  interval plus the delay allowance. Absolute deviations above 3 mg/L
  fail. Deviations strictly between 2 and 3 mg/L are suspect. The
  printed strict inequalities exclude both exact thresholds, so this
  profile assigns both ties to pass. In particular a 3 mg/L departure
  beside the pulse passes even though a 2.5 mg/L departure is suspect.
* **Test 8, flat line.** Compare the current value with each preceding
  value in a complete consecutive window. Use absolute differences
  strictly below 0.01 mg/L. Following the prose's total counts, three
  samples including the current one give suspect and five give fail.
  Repeated zero stays suspect because anoxia is possible. A gap
  interrupts the window. Prior flags stay unchanged. Station 1 at
  seconds 0–4 gives 2, 2, 3, 3, 4. In the synthetic constant field
  this pattern is real, so the flag alone cannot diagnose a stuck sensor.

The checker rejects unknown sources, duplicate identities, bad timing,
malformed or unsupported single readings and incompatible station metadata.
It expects the 23-byte observation header and 18-byte v1 numeric payload
with unit 2. Temperature imports, batches and suppressed reporting need
their own schedules or codecs. The [six tests](test_quality.py) include
independent bytes, reordering one nanosecond around the deadline,
a gap masked by source or shore logs, repeated zeros, threshold ties,
metadata errors and invalid records.
