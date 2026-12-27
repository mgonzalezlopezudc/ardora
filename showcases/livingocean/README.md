# Did the buoy see the front?

Station 1 measures 16 °C at 10 s. In **Missed**, its reading never reaches
the buoy. The station compares later samples with its last **generated**
reading, so the 1 °C threshold never fires again. The buoy has no way to
tell that the front passed. In **Lost**, every sample gets a report.
The 11 s reading reaches the buoy at 11.2932 s.

## Watch one loss change the result

Open the two recordings at the first temperature rise. At 10 s the
station sees 16 °C. Watch its sent count and the buoy's estimate
separately. A missing estimate means the last usable reading has
expired. Only the next periodic sample restores the buoy's view.

| [Lost video, 27 s](media/lost.mp4) | [Missed video, 12 s](media/missed.mp4) |
|---|---|
| ![Periodic reporting after the lost update](media/lost.png) | ![Threshold reporting leaves station 1 without a fresh estimate](media/missed.png) |
| The new sample at 11 s carries the changed value. | The station has sent just two reports and suppresses the unchanged value. |

To reproduce the views in this directory, follow the
[Fusion capture settings](../../doc/project/guide/contribute.md#capture-qtenv-screenshots-and-video)
and add `-c WatchFront -r 0` or `-c WatchMiss -r 0` to the launch.
Use 1366 × 850 at 1× zoom, with message names visible. Run in Express
to 9.99 s, then use Normal through 11.6 s. Display updates use the
station's measurements and the buoy's own cache.

For larger arrays, additional units and independent temperature data,
see [the programme experiments](PROGRAMME.md). The [CoAP replay](management.md)
shows which management messages enter the acoustic link.

## Reproduce the comparison

Use matching ARDORA and INET libraries, Python 3.11 or newer with NumPy
and SciPy, and GNU time at `/usr/bin/time`. From the repository root run

```sh
source ./setenv
python3 -m unittest discover -s showcases/livingocean
python3 showcases/livingocean/check.py --mode release
python3 showcases/livingocean/check.py --mode debug
MODE=release tests/run-test tests/unit/OceanMeasurement_1.test
MODE=release tests/run-test tests/protocol/oceanaccess/OceanControl.test
```

The checker prints a fresh directory. Set `--output PATH` for a new one
or `--read PATH` to recheck captured files. Open `results.json` for the
comparison and each run's `observations.csv` for time and raw bytes.
The scalar and vector files retain module paths, parameters and seeds.
[The recorded comparison](results.csv) contains the columns shared by
both builds. Blank values are undefined or outside that trial's scope.
Each comparison uses run 0, seed set 0, ns resolution and no warm-up.
The checker generates SlowReplay inputs under its result directory.
For a first standalone run use

```sh
cd showcases/livingocean
ardora --release -c Missed -r 0 -u Cmdenv --result-dir="$(mktemp -d)"
```

Trace sources do not use live sensor parameters. Monterey disables two
apps. Collide overrides all three slot assignments. These configurations
can report unused inherited settings. The six separate legacy
`NumericThreshold` and `NumericEverySample` runs use GlobalArp and leave
the inherited ARP retry timer unused.

## Follow one observation

All values below except the Monterey water temperatures are model
settings, protocol sizes or derived results. The synthetic seabed is at
z = −150 m. Three fixed sensors at x = 0, 10 and 20 m share a buoy at
the origin. The front starts at −10 m and moves in positive x at 1 m/s.
The temperature rises from 12 to 16 °C at 10, 20 and 30 s respectively.

```mermaid
sequenceDiagram
    participant S as Station 1
    participant B as Buoy
    participant H as Shore
    Note over S: 10 s, acquire sample 10
    S->>B: 10.010 to 10.1932 s on air
    Note over B: 10.2932 s, admit record
    B->>H: Full, 10.29320765 s at shore
    Note over B: Outage holds the same record until 11 s
    B->>H: Outage, 11.00000765 s at shore
```

The v1 observation header (23 B) carries source, record sequence and
acquisition ns. The individual reading (18 B) has version 1, unit 1 for
Celsius, 2 for oxygen in mg/L, 3 for salinity in g/kg or 4 for
chlorophyll in µg/L, an eight-byte acquisition sequence and
a finite binary64 value, all big-endian. In Suppress the 10 s sample has
record sequence 1. In Full both numbers are 10. Batch uses the existing
Celsius container and flush time, with each acquisition timestamp inside.
Its 256 B MTU and 100 kbit/s rate are specific to that check.

Add 28 B of IP/UDP, 23 B of MAC and 96 physical header bits. At 10 kbit/s
and 100 ms preamble, a single reading takes 183.2 ms. The four 250 ms slots
start 10 ms after each integer second. Each has a 50 ms guard. Add slant
range divided by 1,500 m/s for propagation. In Outage the three 10 s
samples leave the eight-record buoy queue at 11, 11.1 and 11.2 s.
The 100 Mbit/s Ethernet path adds 7.65 µs for this frame.
The checker verifies radio intervals, submission, admission, egress and
unique shore bytes independently. In Collide all stations transmit in
slot zero. All 123 submissions survive in the source log and none arrive.

## Coverage, delay and energy

OceanSensor integrates the first-order response over each constant
part of a step or pulse. It adds bias and Gaussian noise before rounding
to the configured resolution. The comparisons disable all three errors.
Slow starts at 12 °C with a two-second time constant. Station 1 first
reaches 14 °C at its 12 s sample. Replay and SlowReplay use independent
traces, with a 1.1e−9 tolerance for numerical comparisons and exact
byte preservation along each path. The observation cap of 42 cannot
bind in the 41 fixed acquisitions per station.

| 45 s case | Acquisitions | Sent | Shore samples | Radio J | Uncovered | RMSE on covered points (°C) |
|---|---:|---:|---:|---:|---:|---:|
| Full | 123 | 123 | 123 | 45.04032 | 0% | 0.883 |
| Suppress | 123 | 6 | 6 | 19.31904 | 75.6% | 1.789 |
| Adaptive | 33 | 33 | 33 | 25.25472 | 0% | 0.968 |
| Missed | 123 | 6 | 5 | 19.31904 | 80.5% | 1.414 |
| Sleep | 123 | 123 | 122 | 44.99131 | 0% | 0.883 |
| Collide | 123 | 123 | 0 | 39.31195 | 100% | undefined |

Each OceanEstimate subscribes to accepted Celsius readings from one
source. It keeps the newest acquisition and emits only when age is
strictly below five seconds. At seconds 0.9 through 40.9 in one-second
steps, assign x = 0, 5, 10, 15, 20 m to the nearest station, resolving
ties by smaller ID. This gives 205 points. Only the evaluator sees truth.
On the 50 points covered by all three policies, root mean square errors
are 1.789, 1.789 and 1.960 °C for Full, Suppress and Adaptive. An error
calculated over fewer points can fall even when a station misses a change.
A missed crossing or a ratio with zero denominator appears as JSON null.
The delay array follows source ID order and uses the physical crossing as zero.

Adaptive starts with a four-second wait after the first sample. A change
of at least 1 °C sets a one-second interval. At or below 0.25 °C change
it returns to four seconds. Between those limits it retains the last
interval. Hysteresis shows this at 13 and 14 s. Pulse lasts one second.
Two stations miss it between acquisitions. Constant checks a zero-error map.
Alert sends one 12 B message when station 1 observes the rise. Station 2
adds a sample at 12.176666667 s and keeps the 15 s sample. If a
propagation delay puts the requested acquisition between whole
nanoseconds, the sensor samples at the next whole nanosecond. This
also applies when restarting after a missed sample. If the rounded
alert coincides with the regular sample, the station takes only the
regular sample. NoAlert
removes that message. EarlyAlert uses the buoy to send the same ID twice.
Only one extra measurement at 3 s falls between 0 and 5 s.

Integrate the four acoustic radio loads through the stop time including
the final constant interval. Selected powers include 1 W transmit,
0.1 W receive idle, 0.2 W receiving, 0.3 W busy and 1 mW sleep.
Add 5 mJ per acquisition even when suppressed, using an accounting charge
outside the energy store. Divide by unique accepted shore samples, counting
batch items individually. This excludes Ethernet, processing and shore
power. Radiated joules use 1 µW times recorded transmit time and stay
separate. Sleep disables only the buoy during [10, 10.31) s. It saves
0.04901 J but loses the same identity as Lost. These are sensitivity
choices with ideal clocks and zero switching time.

## Control the station remotely

The buoy and sensor are a local experiment. Public ISO/IEC abstracts
give the following scope map. No ISO object identifiers, interoperable
management encoding or conformity claims are implied.

| Reference | Local implementation and limit |
|---|---|
| [30140-3:2018](https://www.iso.org/standard/70767.html) | The buoy is a manager and the instrument is an agent with one UDP endpoint. |
| [30142:2020](https://www.iso.org/standard/53262.html) | One manager reads, writes and receives change indications. Discovery and multi-manager coordination are absent. |
| [30142-2:2022](https://www.iso.org/standard/85500.html) | Two local objects expose read-only current status and a writable sampling interval. All other objects are unsupported. |
| [30143:2020](https://www.iso.org/standard/53263.html) | Environmental monitoring supplies the workload. No other application profile is implemented. |

The local 12 B format is ASCII OC, version 1, operation, unsigned
transaction ID and unsigned interval in ms. Both integers are big-endian
32-bit values. The operation implicitly selects the object. Operations
1 and 2 read status and set interval, 3 alerts a neighbour, 4 returns
status, 5 accepts a pending write, 6 refuses, 7 reports application
and 8 attempts a forbidden status write. The agent checks the configured
address and port. This does not authenticate peers.

Control moves station 1 to 120 m depth. The command leaves at 6.76 s,
takes 160 ms plus 80 ms propagation and arrives at 7 s. The next
acquisitions occur at 10 and 12 s. EqualBoundary delivers at 10 s
after acquisition and changes the schedule only after 15 s. LostReply
ignores the first acknowledgement. A repeated transaction gets the
cached result. Control and Refuse cover stale numbers, changed content,
zero interval and read-only access. Writes accept 1 through 3,600,000 ms.

Poll and Notify each acquire eight samples at station 1 and learn of
the applied change at 10.25 s. Their combined request and reply payloads
cost 96 and 36 B respectively. Other stations continue to transmit.
Across the network 39 and 42 of 43 generated observations reach shore.
The manager's acknowledgement at 7.25 s alone cannot prove application.

## Replay a field

[Monterey](monterey.csv) contains NOAA National Data Buoy Center
[station 46042](https://www.ndbc.noaa.gov/station_page.php?station=46042)
WTMP values from the [rolling feed](https://www.ndbc.noaa.gov/data/realtime2/46042.txt)
retrieved 27 December 2026. The extract selects a continuous six-hour
interval with a 0.8 °C range, 20 November 18:00 to 21 November 00:00 UTC.
The original NOAA values are public domain under the
[NWS reuse notice](https://www.weather.gov/DISCLAIMER.PHP).
ARDORA prepared this subset and simulation independently of NOAA.

* Raw feed SHA-256 is `2b51db058dca947afbe40b42d70922d237b25a5b13debae6f1ba733b7a0f03f0`.
* Extract SHA-256 is `e61a0f4317d7b75e56adfea74b8f81182e0932622c6e002e91a52b39fe56af54`.

[field.py](field.py) places the instrument at the local origin, writes
NetCDF-3 and converts it back to [field.csv](field.csv). The checker
compares that file with the bundled trace. The profile uses
[CF 1.11](https://cfconventions.org/Data/cf-conventions/cf-conventions-1.11/cf-conventions.html),
unpacked Celsius, standard calendar, seconds from a UTC epoch and
rectilinear axes time, depth, north and east. Local distances are metres.
Depth is normalized to positive down. The acoustic link's synthetic
150 m depth has no bearing on the instrument's geographic depth.

For another local grid use `python3 field.py grid.nc samples.csv --depth-north-east 2 0 0 --period 1 --stop 40 --tau 2`.
The importer masks declared missing values and temperatures outside
the inclusive `valid_range` or `valid_min` and `valid_max` bounds.
It rejects invalid coordinates and conflicting bounds.
Multilinear interpolation requires valid nonzero-weight corners and
never extrapolates. An unavailable attempt goes into the JSON sidecar
and consumes the configured per-attempt energy. The first valid reading
after a gap resets the lag state. The trace numbers only valid samples.
Use [the oxygen guide](quality.md) for a separate, known-cadence workload
that preserves missing identities and applies gateway quality checks.

Monterey sends every 600 s. Four buoy sleep cycles occur before 2,400 s,
then the receiver stays awake. The two unused sensor radios remain powered.
All 37 original readings reached shore by 21,600.29320765 s. At 21,605 s
the gateway was empty and four future events remained. The release run
took 1.85 s and peaked at 131,992 KiB on the development host. The values
are input data. There is no independent field record of delivery or
energy with which to validate this synthetic link.
