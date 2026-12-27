# A Coruña spatial channel and receiver

A collector that changes course can query both endpoints at departure.
At 00:00 UTC, two transducers at 10 m depth and 150 m apart have a direct
arrival at 100 ms. The surface reflection follows 0.885 ms later. A 10 ms
burst contributes both powers for 9.115 ms. Its last 0.885 ms contains
only reflected energy. The larger fleet study uses the first arrival and
summed power as a service approximation.

## Reproduce the checks

Use a configured checkout with the corresponding ARDORA and INET libraries,
a C++17 compiler, GNU time and Python with NumPy. Both commands require
fresh output directories. The debug multipath simulation takes longer.

```sh
source ./setenv
work=$(mktemp -d)
python3 showcases/coastalchannel/check.py --mode release --output "$work/release"
python3 showcases/coastalchannel/check.py --mode debug --output "$work/debug"
cmp "$work/release/probe.log" "$work/debug/probe.log"
cmp "$work/release/holdout.json" "$work/debug/holdout.json"
```

The check regenerates the data offline and rejects a different grid, a
missing profile and a deliberately changed arrival. To independently
redownload both gauge series, run the following in the same shell.

```sh
python3 showcases/coastalchannel/prepare.py --fetch --output "$work/fetched"
cmp showcases/coastalchannel/levels.csv "$work/fetched/levels.csv"
cmp showcases/coastalchannel/channel-v3.txt "$work/fetched/channel-v3.txt"
```

## Geography and measured observations

The [A Coruña survey notes](../underwater/coruna/data/README.md) and
[manifest](../underwater/coruna/data/manifest.json) identify the source
GeoTIFF, projection, checksum, licence and independent E4CO and EPCO
landmarks. The [pinned depth grid](../underwater/coruna/data/depth.csv)
contains 217 × 201 native MBAR24 ES400412 samples from 2024. The local
origin is E4CO at 43.363° N, 8.370° W. East and south distances are
metres in World Mercator scaled at E4CO. Depth is positive down from the
IHM hydrographic reference surface (SRVH). Imported INET elevations use
the opposite sign. Each nearest-sample rectangle includes its north and
west edges. The grid depicts the shoreline only where the survey
identifies dry cells. It does not resolve engineered structures, tides or
gaps. No separate breakwater geometry is enabled. Never use this for navigation.

**Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es**

© Instituto Hidrográfico de la Marina. [Noncommercial use only](https://ideihm.covam.es/documentos/LICENCIA_GENERICA_MBAR24_CDIHM.pdf).

[Daily relative sea level](levels.csv) is an extract of the
[JASL/UHSLC Research Quality Tide Gauge Data](https://uhslc.soest.hawaii.edu/erddap/tabledap/global_daily_rqds.html).
The provider permits free use and redistribution, disclaims warranties
and excludes legal use. Source coordinates and station-zero references
are listed in the [station catalogue](https://uhslc.soest.hawaii.edu/erddap/tabledap/global_daily_rqds.subset).
[prepare.py](prepare.py) pins SHA-256 digests of both originals and the
extract. Data retrieved 27 December 2026.

| Source | Latitude, longitude | Input used |
|---|---|---|
| [830A La Coruna](https://uhslc.soest.hawaii.edu/data/csv/rqds/atlantic/daily/d830a.csv) | 43.3667° N, 8.4000° W | 31 May daily values for local baseline, 30 June daily values for replay |
| [208A Vigo](https://uhslc.soest.hawaii.edu/data/csv/rqds/atlantic/daily/d208a.csv) | 42.2333° N, 8.7333° W | Same dates, withheld from channel and fleet |

Time zero is 1 June 1990 at 00:00 UTC. Each noon timestamp indexes
a daily value in millimetres above the gauge's own zero. Missing days,
duplicates and invalid readings in the extract window fail preparation.
The runtime returns −9999 before the first timestamp. Neither gauge is
a sensor in the seabed grid. Their data cannot set the SRVH water level.
Subtract each station's May 1990 mean to compare daily changes. Using
A Coruña as a proxy for Vigo gives **38.54 mm** root mean square error
over the 30 June pairs. See `station-check.csv`. This descriptive
comparison cannot validate the constructed temperature field.

## Spatial and physical assumptions

[CoastalChannel](../../src/ardora/physicallayer/wireless/coastal/CoastalChannel.h)
uses E4CO-v3. The first line gives the western and northern grid edges
and spacing. Next come 121 six-hour rows covering 0 through 2,592,000 s
with seconds, sound speed in m/s and band noise in equivalent watts. The
last 30 rows give daily seconds and A Coruña levels. Keep the file beside
this README so the survey resolves by relative path. Every path checks
the actual extent and maximum ray depth within every crossed cell. Dry or
submerged obstacles can extinguish a ray. Missing soundings, invalid
endpoints, unsupported bands and out-of-grid queries throw. A vehicle
route requires direct clearance even if a reflection could propagate.

No local currents, sound-speed profiles or underwater noise records were
available in the telemetry inputs. The project-generated assumptions are
zero current, a horizontally uniform sound speed of 1500 ± 2 m/s and
noise of 1 pW ± 10% at 11.52 kHz. Both follow a daily sine sampled every
six hours, with linear interpolation at departure. Noise scales as
inverse squared frequency. The model accepts 9440–13600 Hz, uses
15 log10(range) spreading with Thorp absorption beyond 1 m and retains
one quarter of reflected power. It caps total gain at unity, drops a
duplicate surface path for a surface endpoint and omits bottom echoes.
These equivalent powers have no measured hydrophone sensitivity or
pressure calibration. The arrival calculation assumes fixed endpoints
during a burst. The moving-receiver control separately iterates the
intercept time and compares it to the constant-velocity solution.

The image-source solver in [prepare.py](prepare.py) produces
`arrivals-v3.csv` with direct and reflected delay and power at 27
geometry, frequency and time combinations. It has no numerical ray step.
The two-layer reference separately solves Snell's law, compares 30 and
60 bisections with independent travel-time minimization and requires
agreement within 1 ps. Stratification remains an offline check.
The [existing importer](../acousticmobilereplay/README.md) reads the
effective first arrival, summed gain and delay spread in the generated
version 1 dataset. Three 16-byte UDP deliveries match its gain and
timeline. Version 2 prescribed-track limits remain unchanged.

On 120 withheld midpoints and new geometries the largest discrepancy
against continuous forcing was 0.168 ms in delay, below 2.3% in noise
and below 1e−12 relative in gain. The regression limits are 0.25 ms,
2.3% and 1e−12. The probe checks 512 sites × 8 vehicles at three
times, including the final profile, with zero, one and 256 cached
visibility results. Only static geometry is cached. Peak process memory
including the three simultaneous grids is in `peak-kib.txt`. A held
result carries both tap values across profile changes and eviction.
The 30-day simulation uses nanosecond ticks. Even the survey diagonal
plus a 1 s packet and 1 s retention interval stays well within that time
representation. The deployment cutoff still excludes unfinished packets.

## Receiver evidence and limits

[CoastalTracker](../../src/ardora/physicallayer/wireless/coastal/CoastalTracker.h)
uses only the preceding detected frame's radial speed for correction.
It resets after a missed detection or a gap over 1 s. The integral of
a rotating phasor gives the retained power. The checker independently
integrates 8192 phasors for off-grid starts and two frame durations.
[CoastalReceiver](../../src/ardora/physicallayer/wireless/coastal/CoastalReceiver.h)
models ideal coherent uncoded BPSK at 8000 bit/s and 11520 Hz using
4160 Hz equivalent noise bandwidth. All bits must decode. Control
frames span 12–64 bytes. Data frames carry 14 bytes of overhead and
1–16 records of 36 bytes each. The 69 legal size and type combinations
are checked at 5, 7 and 9 dB bit energy to noise density, plus invalid
sizes, rate and band. At each endpoint size and level, 800 independent
four-sample-per-bit synthetic waveform holdouts use seed 430044.
All 9600 frames meet the six-binomial-standard-deviations plus one
count check by group. The equivalent bandwidth and independent errors
are synthetic assumptions. The deployment uses this size-specific
curve separately from the fixed 136-bit modem profile.

The [existing measured replay](../oceanphysics/README.md) retains its
700 frame-grid controls, normalization, geometry and synthetic profile.
[motion.py](motion.py) adds synthetic approach, recession, sudden reversal,
pilot loss and reacquisition to the measured Red 2 phase while preserving
tap powers and relative delays. The underlying data are Li et al.,
[Underwater Acoustic Channel Repository v1.0](https://doi.org/10.5281/zenodo.21287414),
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The perturbation
represents a phase change only. It never adds the Galician path delay
or gain to the measured replay. The recorded transmitter and receiver
IDs, arrival end, mean signal to noise and interference ratio, and
decoded indication identify each 40-bit payload. The passive sink also
sees failed frames. Count its five bytes only with a successful decode.
The motion runs had 48 failures without tracking and 47 with tracking in
100 attempts each. A sensitivity control rejects one arrival and stops
with another frame in flight. These bit-count probes verify lengths,
not the contents of observation bytes.

**Measured modem qualification remains open.** The
[pre-fit evidence gate](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md)
still lacks a rights-cleared complete attempt inventory, validated
decoder, missed detections and enough independent holdout groups.
Channel estimates supply no matched packet outcomes. No field fit was
performed. The synthetic AWGN curve and replay decisions establish no
field error rate or tracking advantage.
