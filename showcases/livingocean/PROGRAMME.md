# What can we infer from the buoy records?

The 48-station trial delivers all 192 reports with distinct time slots.
Pair the stations in 24 slots and **all 192 transmissions still take
place, but the buoy admits none**. Read the radio vectors alongside
the application log to distinguish overlap from a silent source.

Run the [complete comparison](../../tests/maritime/README.md#underwater-programme)
or use the following commands from an activated checkout with NumPy,
SciPy and GNU time. The simulation inputs are in [pilots.ini](pilots.ini).

```sh
out=$(mktemp -d)
python3 showcases/livingocean/programme.py "$out/devices" --mode release
python3 showcases/livingocean/check.py --output "$out/living" --mode release
python3 showcases/livingocean/cooperative.py "$out/living"
```

## Scaling the same offered load (U40)

Each station sends four reports at 16 s intervals. All runs keep the
same 64 slots of 250 ms, the same buoy, rate and receiver. A station
starts 10 ms into its slot and occupies 183.2 ms. Station spacing is
1 m. Pairing stations 24 m apart cannot separate their arrivals by
more than 16 ms at 1,500 m/s. In this geometry both frames are lost.
The buoy MAC sees 96 attempted receptions and drops all 96 as incorrect.
Each overlapping pair produces one failed reception. A disconnected
receiver would also deliver zero, but without those 96 failed attempts.

| Stations | Used station slots | Sent | At shore | Sources represented |
|---:|---:|---:|---:|---:|
| 12 | 12 | 48 | 48 | 12 |
| 48 | 48 | 192 | 192 | 48 |
| 48 | 24 | 192 | 0 | 0 |

[The checker](programme.py) compares every expected byte, the start and
end of each transmission, gateway admission and forwarding, empty queue
and shore receipts. This is a fixed scheduling stress test. It gives no
capacity estimate for random access or a moving array.

## Which variable arrived? (U37)

Salinity (g/kg, unit 3) rises from 34 to 35. Chlorophyll (µg/L, unit 4)
rises from 1.5 to 2.5. Both experiments preserve all 123 individual
readings. In WrongPort the gateway still forwards every record but the
salinity sink rejects all 123 chlorophyll readings. Configure the
sensor's `quantity` and sink's `numericUnit` together. The runs use
separate streams with synthetic values. They exercise unit transport,
leaving sensor chemistry, multichannel sampling and conductivity to
salinity conversion open. See also [oxygen quality](quality.md) and
[management replay](management.md).

## Can neighbors recover a missing view? (U35 and U36)

[The replay](cooperative.py) reads gateway admissions only. For the
first synchronized frame it subtracts slot start and airtime from
arrival, then multiplies by sound speed. The outer two slant ranges
give a horizontal coordinate and two mirror solutions in the vertical
plane. Specifying the surface side resolves the sign. The middle range
must agree within 0.1 mm. Full recovers the buoy at (0, 0) m within
that tolerance. Missing anchors, invalid ranges, disagreement or an
unknown side leave the result unresolved. This tests static geometry
with known timing and y = 0, before introducing clock or navigation noise.

```mermaid
flowchart LR
    A[Station 1 admissions] --> X[Cache 1]
    B[Station 2 admissions] --> Y[Cache 2]
    C[Station 3 admissions] --> Z[Cache 3]
    X <--> Y
    Y <--> Z
    X --> D[Score at each tick]
```

Each cache sees its own admitted stream. A neighbor receives a copy for
the next one-second round. Cache 1 first sees station 3 after two rounds.
Discard samples aged five seconds or more. At 0.9 through 40.9 s, the
isolated cache covers 41 of 123 station and time pairs. Connected peers
cover 120 with 482 offered copies and 0.632 °C root mean square error
on covered points. The field enters only the score. No observations
means undefined error. Copy counts omit framing, loss and contention,
so they cannot establish the radio cost of cooperation.

## Check the instruments and the field separately

* **Response and energy.** The [Sea-Bird SBE 56 manual, pp. 9 and 11](https://www.seabird.com/hubfs/Product%20Assets/SBE%2056/Manuals/SBE56TemperatureRecorder263FW096.pdf?hsLang=en#page=9)
  supplies a 0.5 s time constant and 0.371 µAh per sample. At 3.6 V the
  charge costs 0.00480816 J. Check the step response at every acquisition
  against 16 − 4 exp(−Δt/0.5), with Δt in seconds since front arrival
  and zero before arrival. Keep acquisition joules separate from radios.
* **Radio sensitivity.** [WHOI Micromodem-2, Table I](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/08/Micromodem2_2010.pdf#page=2)
  motivates the 0.3 W receiver and 8 W and 48 W transmit cases.
  Four radios over 45 s consume 227.50872 and 1,128.85272 J. The
  901.344 J difference equals 123 × 0.1832 s × 40 W. The transducer,
  PSK coprocessor and link budget need separate treatment. The test
  changes electrical load alone. These settings are sensitivity bounds.
* **Noise.** Each seed set from 0 to 3 contributes 600 errors about
  12 °C using RNG 1. Require absolute mean below 0.052 °C and standard
  deviation within 0.04 °C of 0.25 °C in each run, with distinct results.
  These tolerances detect drift in a synthetic Gaussian input.
* **Independent temperature series.** [NOAA NDBC station 46012](https://www.ndbc.noaa.gov/station_page.php?station=46012)
  provides 192 hourly WTMP values from 1–8 December 2026 UTC. Fit
  only the even hours. Interpolate the 95 interior odd hours and
  exclude the final hour without a right anchor. Mean absolute error
  is 0.02895 °C against 0.03579 °C for holding the previous value.
  The largest interpolation error is 0.20 °C. The [acceptance rule](../../audit/ocean/README.md)
  applies to the mean. This checks offline gap filling at one station
  using a future reading. It cannot establish forecast or modem accuracy.

The [station extract](halfmoon.csv) is an independent selection from the
[rolling NDBC feed](https://www.ndbc.noaa.gov/data/realtime2/46012.txt)
retrieved 27 December 2026. Preserve UTC and WTMP in °C. The rolling
source SHA-256 was
`78a2011d2bbe813c3cf4d7cc7ab3d5b25487239e8c8d5ed7de8b01b7fc247adb`.
The checker pins the extracted file so later feed updates cannot
change the comparison. See the [NWS reuse notice](https://www.weather.gov/DISCLAIMER.PHP).
NOAA has not endorsed this analysis.
