# Vertical sound travel time from a field profile

How much delay does a uniform sound speed miss over 17.61 m? For this
single cast, ARDORA's 1500 m/s constant gives an arrival **292 µs later**
than the time derived from the sampled profile. A constant taken from the
shallowest sample happens to be closer than the line through both endpoints.

## Replay

From a built ARDORA checkout, run the offline tests and fetch the pinned
ISS sample into a temporary directory. Skip the download if you already
have the matching file. The comparison tool only reads local data.

```bash
source ./setenv
python3 showcases/maritimecoast/acoustic/test_profile.py
work=$(mktemp -d)
rev=2c848bbd1d35f5b5c9048a2ab6bc137341a30309
file=assvt17260_174600_dat_filt.svp
curl -fL "https://raw.githubusercontent.com/hydroffice/hyo2_soundspeed/$rev/data/input/iss/$file" -o "$work/$file"
python3 showcases/maritimecoast/acoustic/compare.py --mode release "$work/$file" --results "$work/runs"
```

Use `--mode debug` for a debug build. Omit `--results` to discard the three
runs after comparison. A retained output directory must be new.

The [HydrOffice Sound Speed Manager sample](https://github.com/hydroffice/hyo2_soundspeed/blob/2c848bbd1d35f5b5c9048a2ab6bc137341a30309/data/input/iss/assvt17260_174600_dat_filt.svp)
has SHA-256 `1e3dcc295adf1baedde4539f90f71aebdbf4c27eca41275db2188c684fefa449`.
The script checks this digest before launching ARDORA. Following the
[ISS reader](https://github.com/hydroffice/hyo2_soundspeed/blob/2c848bbd1d35f5b5c9048a2ab6bc137341a30309/hyo2/ssm2/lib/formats/readers/iss.py),
the header places the cast at 29.081667° N, 93.427333° W on 17 September
2017 at 17:46 UTC. Each row gives depth in metres and speed in m/s in its
first two columns. This cast comes from outside A Coruña.

## Interpreting the comparison

The reference uses all 80 samples, from 1.73 to 19.34 m. Between adjacent
samples, assume the sound speed varies linearly with depth. For a layer of
thickness *h* with speeds *a* and *b*, the integral of reciprocal speed is
`h log(b/a) / (b − a)` seconds, or `h/a` when both speeds are equal. Summing
the 79 layer times gives **11.448004828 ms**. There is no extrapolation.

The [acoustic radio pair](../../acoustic/omnetpp.ini) sends one packet in
each run. Both radios have the same horizontal position. The local vertical
origin is the shallow sample, so the transmitter is at *z* = 0 m and the
receiver at *z* = −17.61 m. `AcousticSspPropagation` uses the direct path
with reflection and refraction disabled. The script subtracts the source's
entry into TRANSMITTING from the receiver's entry into RECEIVING in the
OMNeT++ vectors. This excludes the packet's 1.1 s airtime. It requires one
start of each kind and agreement within one simulation tick (1 ps) with
the analytical integral for each **simulated** speed law.

| Release run | Sound speed (m/s) | Simulated delay (ms) | Simulation minus profile (µs) |
| --- | --- | ---: | ---: |
| Default constant | 1500 | 11.740000000 | +291.995172 |
| Shallow constant | 1538.26 | 11.447999688 | −0.005140 |
| Linear | 1538.26 to 1538.62 | 11.446660305 | −1.344523 |

The shallow speed almost equals the effective speed of 1538.2593 m/s
obtained by dividing the distance by the integrated time. The linear fit
misses a dip to 1537.86 m/s at 4.07 m. A different cast could reverse
the ranking. The digits show numerical differences between models.
The sample provides no measured arrival times, modem latency, uncertainty
bounds or evidence of prediction accuracy at another location.
