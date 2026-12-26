# How much of the coast can a vessel hear?

Place one ship 10 km from shore. In `OpenWater`, shore decodes 12
reports in 180 s. Add a synthetic 150 m ridge halfway along the same
path. In `Headland`, shore decodes none. The transmitting vessel and its
schedule are unchanged.

Run the four propagation cases and the hydrographic scenarios from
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
