# Observatory VI — can a network recover from scarce power?

Use the [results](../../audit/ocean/vi/README.md) to compare eight paired
years under three policies. The [manual](doc/index.rst) follows one
collector. The [offline explorer](doc/explorer.html) displays the
deployment summaries, intervals and a daily reference trace.

The [adaptive alarm comparison](../../audit/ocean/vi/detection/README.md) replays the same
2,920 events with local and sector temperature baselines.

## Reproduce the checks

Use the [supported dependencies](../../COMPATIBILITY.md), both ARDORA build
modes, Python 3.14 and a C++17 compiler. Run from the repository root.
Build the two modes serially. The runner needs an activated environment
and an unused output path for each run.

```bash
source ./setenv
make MODE=release -j3
make MODE=debug -j3
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py observatoryvi --mode "$mode" --output "$work/$mode" || exit 1
done
for file in native/results.csv checks.txt runs.csv; do
    cmp "$work"/{release,debug}/observatoryvi/"$file"
done
python3 showcases/observatoryvi/check.py --mode release --study --jobs 5 --output "$work/year"
for file in runs.csv hashes.json inference.json manifest.json; do
    cmp "$work/year/$file" "audit/ocean/vi/$file"
done
python3 -m unittest discover -s tests/validation -p test_observatoryvi.py
python3 showcases/observatoryvi/doc/build_explorer.py --output "$work/explorer.html"
```

The compact run uses three days and seed 899. Each invocation first
checks moving arrivals, runs actual [native packet exchanges](native/README.md)
and builds the C++ power, bearer, environment and backhaul controls.
The BPv7 test links to the selected ARDORA library. The main campaign
executes a standalone model. The printed application ACK delay determines
the acoustic admission limit. The `cmp` checks assume the reference
compiler and platform. Check individual numeric fields on other systems.
The explorer reads the archived inputs by default.

To replay the sensor diagnostic separately, run the following in the
same shell.

```bash
c++ -std=c++17 -O3 -Isrc audit/ocean/vi/threshold.cc -o "$work/threshold"
"$work/threshold" >"$work/threshold.csv"
cmp "$work/threshold.csv" audit/ocean/vi/threshold.csv
```

## From storage to shore

1. **Input and storage.** Each instrument begins with 24–38 J. Nominal
   raw input is 43 µW except on days 80–159, when it falls to 7 µW.
   Apply a fixed site multiplier of 0.7–1.3 and convert 82% into stored
   energy. Capacity falls from 40 J by 0.03% of initial capacity per day.
   A seasonal temperature proxy reduces available energy in colder water.
   The discharge curve in `Power.h` maps stored fraction to open-circuit
   voltage. The controller shuts down below 2.94 V or when the accessible
   reserve cannot cover another 2 mJ measurement. Restart requires 2 J
   above the temperature-dependent cutoff. Background draw is 24 µW while
   active, 4 µW while conserving and 1 µW while offline.
2. **Policy.** P0 samples once every six slots, staggered by site. P1 and
   P2 project 14 days of net energy at the current input and 25 µW demand.
   Below 5 J projected reserve, choose the shortest affordable period
   among 6, 9, 18 and 36 slots using a 2 mJ measurement and two 5 mJ
   transmission allowances. At the 36-slot limit demand can still exceed
   supply. Each day one instrument with the worst negative projection and
   at least 4 J headroom may receive up to 20 J of external service.
   A deferred request counts once per day. The forecast assumes persistence
   and has no access to the true future input.
3. **Observations.** The [field model](ENVIRONMENT.md) generates one
   three-slot warming event per day. The four-by-four patch moves one
   column per slot inside a sector. A measurement is high at 17 °C or
   above. The controller sees temperatures, operating state and charge.
   Only the scorer reads the daily event location and onset.
4. **Inspection.** Each sector has one vehicle. Every 20 minutes it visits
   the next site in a serpentine pattern at 48 m depth, two metres over
   the 50 m instrument plane. Each slot contains an idealized inspection
   and return to the surface. The 300 s travel and offload allowance is a
   scheduling assumption. This experiment does not integrate vehicle
   propulsion, docking or avoidance.
5. **Communication.** For P0 and P1 use acoustics only. P2 tries an
   aligned optical path out to 48 m when estimated transmission through
   the water exceeds 10%. The 85% pointing probability, extinction and
   residual loss depend on synthetic inputs. At most 3 m away a magnetic
   coil can take over, with an inverse sixth-power coupling approximation.
   Remaining traffic uses acoustic admission credits, rotating sender
   priority. The per-collector quota is floor(900 / 37.129367516) = 24
   attempts. Acoustic success uses a synthetic gain-to-noise curve.
   The annual links extrapolate [three seasonal arrivals](environment/)
   to inspection geometry. This is a sensitivity experiment. The
   30 tracked moving-link records serve as independent replay controls.
6. **Energy and custody.** The optical attempt costs 0.25 mJ and the coil
   costs 0.55 mJ. Acoustic cost is 1 mJ plus 2 mJ per second of propagation
   delay. Charge every attempt, including failed probes. At most one
   pending reading per site survives into the next slot. A source
   discards an unsuccessful reading at age two. The [gateway](BACKHAUL.md)
   retains successful collections while it waits for VDES or satellite
   capacity. The original acquisition time determines expiry.
7. **Scoring.** At slot close count a site as fresh through age 12 slots
   using only the newest unique shore observation. To issue a warning,
   require high readings no more than two slots old from two neighbouring
   sites, including diagonals in the same sector. The lowest eligible
   neighbour ID breaks ties. Retain the newest high even after a low
   reading. A sector must wait six slots between warnings. Match a warning
   within four hours of onset when at least one witness was inside the
   patch during its acquisition. Score each event once. Suppress warnings
   exactly at the exclusive cutoff but count final map freshness.

The first P2 run writes every shore receipt. All other runs retain high
receipts, hidden event records and daily aggregates for independent
checks. The [campaign archive](../../audit/ocean/vi/) stores hashes of the
large logs. The [Fusion replay](doc/replay/README.md) reads the archived
trace and requires Qt 6 development files plus pkg-config.
