# How much of the coast can a vessel hear?

Place one ship 10 km from shore. In `OpenWater`, shore decodes 12
reports in 180 s. Add a synthetic 150 m ridge halfway along the same
path. In `Headland`, shore decodes none. The transmitting vessel and its
schedule are unchanged.

Run the fixed and moving radio cases and the hydrographic scenarios from
the ARDORA root after a release build.

```bash
source ./setenv
python3 tests/maritime/harbour_services.py
uv run --with h5py python showcases/maritimecoast/check_hydro.py
```

## Change the propagation model

[paths.py](paths.py) evaluates [ITU-R P.1812-8](https://www.itu.int/rec/R-REC-P.1812-8-202509-I/en)
on two sampled terrain profiles. Both have 10 and 20 m antenna heights,
vertical polarization, 100 m spacing and zero clutter height. The path
uses sea cells except where the triangular ridge rises above sea level.
The coordinates near A Coruña supply climate inputs. The ridge is invented.

| Configuration | Assumption | Decoded at shore |
|---|---|---:|
| OpenWater | 114.057532 dB median basic transmission loss at 162 MHz | 12 |
| Headland | 128.465418 dB under the same conditions | 0 |
| TwoRay | INET flat-sea reflection | 12 |
| CurvedEarth | Spherical-Earth diffraction over 0.09° latitude | 12 |

The generated [corrections](paths.inc) subtract the free-space loss
at the fixed slant distance. INET applies that difference as system
loss on both AIS frequencies. This preserves the small free-space
frequency dependence. The correction belongs to this single fixed
pair. Recompute it if the endpoints change. The curved-Earth control
uses geographic coordinates and has a slightly different path length.

The −80 dBm receiver threshold was chosen to separate the two link
budgets. The P.1812 time percentile sets a deterministic path condition.
It does not specify a probability of losing a packet. For comparison with
measured bursts see the [field record checker](field/README.md).

### Recompute the fixed-link inputs

Use [Py1812 at 6c9061d](https://github.com/eeveetza/Py1812/tree/6c9061dd022e93c84169059a016643926ce89964)
with NumPy. Follow its digital map instructions to place the ITU
`DN50.TXT` and `N050.TXT` files in `src/Py1812/maps` and run
`initiate_digital_maps.py` from `src/Py1812`. The external maps and
library stay outside ARDORA. With `PYTHONPATH` including the library's
`src`, run `python3 validateP1812.py` in its `tests` directory. The
pinned implementation passed its 63 reference cases in the development
environment. From this directory run `python3 paths.py` to regenerate
`paths.inc`. The shipped inputs require no external propagation package.

## Follow a ship through the shadow

Shore goes **99.813 s between decoded reports** in `TrackRidge`. The
ship keeps transmitting during this gap. It sends nine reports whose
signals reach shore below the chosen receiver sensitivity.

![The open-water run delivers 26 reports. Nine consecutive signals fall below the receiver threshold behind the ridge.](crossing.svg)

Run the command at the top of this page to get `crossing.csv` in the
printed results directory. To run just the ridge case from the ARDORA
root, use

```bash
ardora --release -u Cmdenv -f showcases/maritimecoast/crossing.ini -c TrackRidge -r 0
```

All four runs in [crossing.ini](crossing.ini) use seed 1 and last
320 s. The ship travels east at 5 m/s, from x = −800 to +800 m. Its
antenna is at y = 0 m, z = 10 m. Shore stays at (0, −10000, 20) m
in local scene coordinates. The first transmission starts at 60.400 s.
The checker compares the actual radio start and end times and the
channel at shore across all four runs.

| Run | Propagation | Shore sensitivity | Decoded | Longest interval between reports |
| --- | --- | ---: | ---: | ---: |
| TrackOpen | Open water profile | −80 dBm | 26/26 | 10.400 s |
| TrackRidge | Ridge profile | −80 dBm | 17/26 | 99.813 s |
| TrackSensitive | Same ridge | −90 dBm | 26/26 | 10.400 s |
| TrackTwoRay | INET flat-sea reflection | −80 dBm | 26/26 | 10.400 s |

Read the `TrackRidge` row for 120.400 s. The vessel is at x = −198 m.
The loss on AIS 1 is 121.716 dB. With 12.5 W (40.969 dBm) transmitted
and unit antenna gains, the expected received power is −80.747 dBm.
Shore detects energy but does not attempt to decode. In `TrackSensitive`
the same burst clears the lower threshold. The 99.813 s interval runs
from the last decoded report at 111.038 s to the next at 210.851 s.
It includes the wait for the next scheduled transmission.

### Use a different track profile

`CoastalTrackPathLoss` accepts a reciprocal link between one fixed
antenna and a straight track parallel to the local X axis. In
[track-ridge.xml](track-ridge.xml), the root fixes both geometries and
the two bounding frequencies in Hz. Each sample gives the ship's x in
metres and total basic transmission loss in dB at each frequency.
Supply at least two samples in increasing x order. Keep the medium's
range filter and neighbour cache disabled because equal distances can
give different losses.

At each reception the model uses the transmitter's start position
and the receiver's arrival position. It linearly interpolates dB
between neighbouring samples, then across the frequency band, and
converts the result to a power ratio. It rejects positions outside the
profile (allowing 1 µm roundoff) and frequencies outside the band.
Radios sharing the same mobility module have unit local gain. This
profile supports neither ship-to-ship paths nor arbitrary turns.

[tracks.py](tracks.py) computes median losses at 161.975 and 162.025 MHz
with the same antenna heights and polarization as the fixed example.
The invented ridge peaks at 150 m, 5 km north of the track. Its height
falls linearly to zero 200 m east or west and 500 m north or south of
the peak. Each path samples that surface at 100 m intervals of northing.
Approximate endpoint coordinates near A Coruña supply climate inputs.
No field data were used to set the threshold or terrain.

With the Py1812 setup above, run these commands from this directory.
Replace the last argument with the path from your run.

```bash
python3 tracks.py
python3 check_paths.py --crossing /path/to/crossing.csv
```

The open-water table uses 25 m spacing. The ridge table refines this
to 5 m and then 1 m near its edges. Across both carriers and both
tables, 1,440 direct predictions at quarter, half and three-quarter
positions differed from interpolation by at most 0.026 dB. Direct
predictions at the actual transmission positions also gave the same
78 receive decisions in the three profile runs. These comparisons
test replay against the pinned predictor. The [Irish Sea field
comparison](MEASUREMENTS.md) covers a different frequency and a fixed
path. Neither experiment gives a coverage guarantee for this coastline.

## A drifting buoy and a delayed water level

[hydro.py](hydro.py) accepts a bounded subset of
[IHO S-102 3.0, S-104 2.0 and S-111 2.0](https://iho.int/en/standards-and-specifications).
It reads one regular EPSG:4326 coverage per file. Supply coincident,
increasing longitude and latitude grids, a common vertical datum for
depth and water level, and the same UTC sample times for current and
level. The first time is the scenario epoch. The model accepts small
local areas with no longitude wrap. It does not reproject or interpolate
between products.

Use numbered HDF5 groups such as `Group_001`. The converter also accepts
the older example spelling `Group.001`. It reads `values[row, column]`
from the southwest point with longitude varying fastest. It assumes
linear scanning and `startSequence="0,0"` when omitted and rejects other
orders. The accepted offsets depend on the product.

* [S-102, Figure 4-5 and Tables 10-3 and 10-4](https://iho-ohi.github.io/S-102-Product-Specification/documents/3.0.0/document.html)
  centres each cell on its grid point. The converter assumes
  `dataOffsetCode=5` and positive-down depth. It accepts station depths
  from −14 to 11,050 m inclusive and rejects the 1,000,000 m fill value.
* [S-104, Tables 5-1 and 12-2](https://www.bshc.pro/wp-content/uploads/S-104_Product_Specification.pdf)
  and [S-111, Table 12-2](https://metanorma.github.io/iho-s-111/documents/2.0.0/document.html)
  allow both vertex and centre sampling. This converter accepts only
  lower-left vertices (`dataOffsetCode=1` or omitted) for these two
  products. Supply the S-104 root `verticalCS`. A level 35 cm below
  datum can be encoded as +0.35 m with 6498 (down) or −0.35 m with
  6499 (up). Both yield −35 cm on AIS and a 7.15 m water column for
  a 7.5 m charted depth.

```bash
uv run --with h5py python hydro.py depth.h5 water.h5 current.h5 \
    --lon -8.385 --lat 43.369 --radius-m 25 --delay-s 120 --out /tmp/harbour-input
```

The converter prints the epoch. Set the simulation epoch and AIS
application epoch together. For the matching A Coruña time origin
(1781424000), override `*.shore.aisApp.schedule` with
`xmldoc("/tmp/harbour-input/hydro.xml")` in a configuration extending
`Hydrography` in [harbour.ini](../vdes/coruna/harbour.ini).
The included [hydro.xml](hydro.xml) uses zero extra delay.

* Positive depth below chart datum plus signed water level gives
  the water column at the station. The reference CSV stays with the
  evaluator. The ship only receives the transmitted level.
* Surface current directions point toward travel, clockwise from north.
  A one-knot easterly flow carries the mark 30.87 m in one minute,
  beyond the 25 m watch radius. An equal westerly flow returns it.
  At each step the nearest grid cell at the previous fix supplies the
  velocity over the following interval. This local calculation describes
  surface drift only.
* The station submits weather 90 s after each sample plus the selected
  extra delay. It reports the aid after 100 s. These delays are scenario
  settings. Both runs apply a 180 s age limit. In `OldWeather`, shore
  [waits an extra 120 s](hydro-delayed.xml) before submitting each level.
  The original sample times travel with the reports, so the ship rejects
  all three levels. The buoy reports keep their original schedule.

[check_hydro.py](check_hydro.py) builds synthetic 3 × 5 HDF5 grids.
Only the next column carries the return current. The checks compare both
schedules byte for byte and exercise the depth limits, vertical axes,
unsupported offsets, grid ordering and mismatched datums. The converter
reads the named fields it needs and assumes their product units.
Full product validation and survey accuracy are outside this example.

## Compare measured inputs

The [Irish Sea field-strength study](MEASUREMENTS.md) evaluates the path
model. The [sound-speed cast](acoustic/README.md) tests how a vertical
speed profile changes propagation delay. The tide replay below tests what
a vessel actually receives. Each uses a different site.

### Replay measured water levels

Download the two CSV files from the [NOAA CO-OPS data API](https://api.tidesandcurrents.noaa.gov/api/prod/)
and run from the ARDORA root with a release build.

```bash
source ./setenv
work=$(mktemp -d)
url='https://api.tidesandcurrents.noaa.gov/api/prod/datagetter?begin_date=20230701&end_date=20230701&station=9414290'
for product in water_level predictions; do
    curl -fsSL "$url&product=$product&datum=MLLW&time_zone=gmt&units=metric&format=csv" -o "$work/$product.csv"
done
python3 showcases/maritimecoast/check_tide.py "$work/water_level.csv" "$work/predictions.csv"
```

[Station 9414290 in San Francisco](https://api.tidesandcurrents.noaa.gov/mdapi/prod/webapi/stations/9414290.json)
reports heights in metres relative to mean lower low water (MLLW).
[check_tide.py](check_tide.py) pins both file digests, matches all 240
UTC timestamps on 1 July 2023 and checks verified flags. NOAA marks the
11:30 value as [inferred](https://api.tidesandcurrents.noaa.gov/api/prod/responseHelp.html).
For the other 239 records, observed minus predicted height averaged
+0.10259 m. The mean absolute difference was 0.10259 m and the largest
absolute difference was 0.140 m. Both series come from NOAA.

The first five observations span 00:00–00:24 UTC. Round to the nearest
centimetre, with ties away from zero. The station submits each sample
90 s later. The receiver's NMEA log must contain the same five UTC minutes
and **121, 122, 124, 127 and 129 cm**. The first reading is 1.207 m and
the fourth is 1.265 m. The program checks the AIS fields independently
of the receiving application. Add `--mode debug` to repeat in debug mode.

This experiment reuses the A Coruña radio geometry and changes the
measurement position and clock. The report carries no vertical datum
identifier. Both ends assume MLLW here. Never combine these San Francisco
levels with the A Coruña depth grid. This exercise measures transmission
fidelity and makes no tide forecast or local depth estimate.
