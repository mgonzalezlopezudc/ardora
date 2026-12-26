# AIS reception intervals at a shore station

The field and simulated median intervals between reports received at shore
matched at 10, 6 and 2 seconds across three speed bands. The isolated Class A
ship simulation understated how often the shore receiver went more than
1.5 times the nominal interval without an update.

## What the receiver saw

[Kontopoulos, Vodas, Spiliopoulos, Tserpes and Zissis (2020), *Single Ground
Based AIS Receiver Vessel Tracking Dataset*](https://doi.org/10.5281/zenodo.3754481)
provides 24 hours of decoded messages from one receiver near Piraeus, Greece,
starting at 22:00 UTC on 29 February 2020. The authors report no downsampling,
filtering or cleaning. The archive contained 371,585 rows from 361 anonymized
ship identifiers. It was used for comparison only. No model parameters were
fitted to these observations.

| Speed (knots) | Ships | Field intervals | Field median (range of ship medians), s | Simulated intervals | Simulated median, s |
| --- | ---: | ---: | ---: | ---: | ---: |
| 6–12 | 104 | 16,806 | 10 (2–31) | 177 | 10 |
| 16–21 | 18 | 1,946 | 6 (2–12) | 295 | 6 |
| 25–35 | 3 | 3,056 | 2 (2–3) | 894 | 2 |

A ship can contribute to multiple bands. The fastest band contains only
three ships despite the large interval count. The screen retained 16, 0
and 13 same-second pairs respectively. One additional slow-band interval
was excluded because its ship had fewer than ten qualifying pairs.

| Speed (knots) | Within 1 s of nominal, field | Within 1 s, simulation | Long gaps, field | Long gaps, simulation |
| --- | ---: | ---: | ---: | ---: |
| 6–12 | 59.8% | 100% | 24.0% | 0% |
| 16–21 | 50.7% | 100% | 32.0% | 0% |
| 25–35 | 64.5% | 100% | 34.9% | 0% |

These percentages are medians across ships or runs. For example, at
16–21 knots a long gap exceeds 9 seconds. Two simulated gaps lasted
12 seconds, both in seed set 1. The other two runs had none, so the
median share was zero. One simulated gap exceeded 3 seconds in the
fastest band.

The archive lacks message numbers, transmission times and failed attempts.
A 12-second gap could follow an unheard report, a different reporting
schedule or a change in reception conditions. The data cannot distinguish
them. The single-ship simulation uses the traffic density showcase's
geometry and receiver, without the other ships near Piraeus. This comparison
cannot establish packet loss, transmitter compliance or tracking accuracy
in that port.

## Comparison design

Use the full day in the [INFORE single receiver archive](https://zenodo.org/records/3754481).
Keep passenger, cargo and tanker type codes 60–89 as a proxy for Class A.
The archive does not identify transmitter class or navigation status.
Choose bands away from the [Class A model's](../../src/ardora/linklayer/ais/AisClassACadence.h) 14 and 23 knot transitions.

| Speed at both endpoints (knots) | Simulated speed (m/s) | Nominal interval (s) |
| --- | ---: | ---: |
| 6–12 | 5 | 10 |
| 16–21 | 10 | 6 |
| 25–35 | 15 | 2 |

Sort each ship's observations by time, preserving file order for ties.
Screen adjacent pairs for the same eligible ship type and speed band,
at most 1 knot of speed change and at most 3 degrees of course change.
For example, a change from 359° to 2° qualifies. Missing speed, course
or type breaks a pair.
Keep zero gaps and long gaps. Require at least ten qualifying intervals per
ship in a band. These screening choices approximate steady motion at the
endpoints. A ship may turn between observations.

Compare the median of ship medians with the median of simulation run
medians. Also report the median share within one second of nominal and
the median share above 1.5 times nominal. Give each ship equal weight
within its band. Use whole-second timestamps for both sources, truncating
simulation arrival times before subtraction. These are descriptive
statistics. The one-second window reflects timestamp precision and is
not an acceptance criterion for field accuracy.

Use one straight-running Class A ship and a shore station for each
speed, with seed sets 0, 1 and 2. Measure arrivals in [120, 720) seconds
of a 721-second run to exclude initial channel entry.
The [configuration](ais-cadence.ini) inherits the compact fleet geometry
and grouped random streams. The command-line speed overrides the default
fleet speed, so Cmdenv reports that the inherited speed entry had no effect.
The analysis checks the speed in decoded messages. The reported course was
90.0° or 90.1° as the ship moved east in scene coordinates. The simulation
check allows 0.2° around east to accommodate geographic projection.

## Reproduce the comparison

Use the [build instructions](../../README.md#build-ardora) and load the
ARDORA environment. The original archive is available from Zenodo under
[CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/).
Keep it outside the checkout. The script verifies its SHA-256 digest and
writes aggregate field statistics only.

```sh
work=$(mktemp -d)
curl -fL 'https://zenodo.org/api/records/3754481/files/INFORE_AIS_dataset.zip/content' -o "$work/ais.zip"
python3 tests/maritime/ais_cadence.py "$work/ais.zip" "$work/release"
cat "$work/release/comparison.json"
```

With a matching debug build, repeat the comparison in a fresh directory.

```sh
python3 tests/maritime/ais_cadence.py "$work/ais.zip" "$work/debug" --mode debug
cmp "$work/release/comparison.json" "$work/debug/comparison.json"
```

Both sets of nine runs produced identical summaries with OMNeT++ 6.5.0
and INET 4.8.0. Inspect `environment.json` for library hashes, `runs.json`
for run completion and each run directory for commands, logs, scalars and
observer records. The script links each simulated position delivery to a
decoded reception and radio transmission. It checks the run identity,
window, source, receiver, transmission count and nominal median in each
run. The measured field values remain observations even if they disagree
with a simulation.

Run the offline controls without the archive or simulator.

```sh
python3 -m unittest discover -s tests/maritime -p test_ais_cadence.py
```
