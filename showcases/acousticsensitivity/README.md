# When do neighboring receivers fail together?

An alarm that needs two witnesses depends on who loses the same transmission
opportunity. If each of four sites fails independently with probability ¼,
all four fail together once in 256 frames on average. If one outage covers
the four sites, the same event occurs once in four frames. The
[matched study and native checks](../../audit/ocean/acousticsensitivity/README.md)
show how much this distinction changes the result and which parts of the
model agree with ARDORA's JANUS receiver.

## Choose a link

Use [Channel](channel.py) for a service decision on a zero-based 8 × 8 grid.
Frame numbers count from the beginning of the deployment. Supply the actual
attempt index even when an earlier opportunity went unused. A successful
link returns `True`.

```python
from showcases.acousticsensitivity.channel import Channel, receive

link = Channel(4101, "spatiotemporal", loss=0.25, persistence=0.75)
available = link(frame=13, site=9, attempt=0)
rx = receive(distance_m=1000, draw=0.6)
print(rx.success, rx.delay_s, rx.per)
```

| Mode | Sites sharing a draw | Time covered |
|---|---|---|
| independent | One | One attempt |
| temporal | One | A frame, with possible carry-over |
| spatial | Fixed 2 × 2 tile | A frame |
| sector | Entire 8 × 8 sector | A frame |
| spatiotemporal | Fixed 2 × 2 tile | A frame, with possible carry-over |

The upper-left site supplies each tile's draw. Sites 0, 1, 8 and 9
therefore share a state, while 1 and 2 sit across a boundary. Higher
sectors use successive groups of 64 sites. At each new frame a persistent
link keeps its previous state with probability 0.75. Otherwise it draws
a fresh state with the original loss probability. The first state already
has that distribution. With loss 0.25 the probability of two successive
losses is 0.25 × (0.75 + 0.25 × 0.25) = 0.203125. This construction
preserves the marginal loss even for a sparse sequence of queries.
It assumes abrupt tile edges and a single time scale measured in frames.

Use `receive` for one physical hop and supply a uniform variate in [0, 1).
The example succeeds because 0.6 exceeds its 0.50534 packet error
probability. Propagation alone takes ⅔ s at the default 1,500 m/s.
For a baseline packet, add 1.1 s of airtime and any `spread_s` before
the decision. Access delay belongs to the sender. Distances from 0 to
100 km are accepted, with unity gain inside the 1 m reference distance.
The input range is a numerical guard. It implies no usable modem range.

The 11.52 kHz link uses 1 µW equivalent transmit power, a spreading
exponent of 1.5 and Thorp absorption from
[AcousticPathLoss](../../src/ardora/physicallayer/wireless/acoustic/AcousticPathLoss.cc).
An in-band background of −84 dBm puts the 1 km link near the middle of
the [synthetic test curve](contrast.csv). The dBm values refer to 1 mW
of equivalent power. There is no conversion to hydrophone pressure.
At less than −90 dBm minimum signal power the model rejects the packet.
Otherwise it interpolates the failure probability from one at 5 dB to
zero at 10 dB, clamping beyond that interval. The
[profile](contrast.txt) uses the contrast values from
[JanusPerReception](../../tests/protocol/janus/JanusPerReception.test)
with whole-frame **mean** linear signal-to-noise-and-interference ratio
(SNIR) converted to dB. The fixture's original statistic was the minimum.

Three optional settings change the effective power.

* With both endpoints at 20 m depth, a surface image adds a path of
  length √(distance² + 40²) m. Its attenuated power is multiplied by
  `surface_power`. The two powers are added and averaged over the
  interval from the first arrival to the last echo. The weakest isolated
  segment controls sensitivity.
* A radial speed gives an offset of 11,520 × `radial_mps` / `speed_mps`
  Hz. The power multiplier 1 / (1 + (offset / 20 Hz)²) follows the
  [opt-in Doppler setting](../../src/ardora/physicallayer/wireless/acoustic/AcousticPathLoss.ned).
  The caller supplies distance at departure.
* A residual synchronization error smaller than a 6.25 ms chip retains
  the squared overlap (1 − |`offset_s`| / chip duration)². This assumes a
  rectangular chip and no useful contribution from its neighbors.
  It is an offline sensitivity assumption. No receiver estimates the offset.

The reduced model checks acoustic sensitivity before the two effective
receiver penalties. The native Doppler option changes received power itself.
All moving test cases stay above sensitivity under either convention.
The native multipath model permits stationary endpoints and disables
the Doppler penalty. The combined experiment is consequently an offline
approximation. Coherent cancellation, equalization, false locks, hopping
and decoder acquisition remain outside these calculations.

## Reproduce

From the repository root run the paired study with Python 3.11 or later.
The recorded Python version is 3.14.4. Each seed is a restartable block.
A second invocation at the same path verifies stored blocks against the
same source files and design.

```sh
set -e
work=$(mktemp -d)
study=showcases/acousticsensitivity
archive=audit/ocean/acousticsensitivity
python3 "$study/test_channel.py"
python3 "$study/study.py" "$work/paired" > "$work/paired.json"
diff -u "$archive/paired.json" "$work/paired.json"
python3 -m unittest discover -s audit/ocean/calibration -v
```

Keep the shell variables above. Select [matching INET and ARDORA builds](../../README.md)
and activate the environment with NumPy installed. Use fresh output
directories for the ten native runs in each mode. The [checker](check_native.py)
reads the simulator vectors and scalars directly. The [negative controls](mutations.py)
then challenge the weak-interference and sensitivity comparisons using
temporary copies of the traces.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py --mode "$mode" --jobs 2 \
        --pattern '^showcases/acousticsensitivity/omnetpp.ini:' "$work/$mode"
    python3 "$study/check_native.py" --mode "$mode" "$work/$mode" > "$work/$mode.json"
    diff -u "$archive/native.json" "$work/$mode.json"
    python3 "$study/mutations.py" "$work/$mode"
done
```
