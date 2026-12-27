# How long can a feedback report guide a transmission?

At the second offer the last measurement is 1.633333333 s old.
Sending a 300-bit frame at 2,000 bit/s adds 150 ms. The selected
66,666,667 ns one-way allowance brings its age at reception end
to **1.85 s**. In the [feedback comparison](../../../../../showcases/acousticchannels/reception-end.ini)
that lifetime is exclusive. A report accepted on arrival can still
be too old to choose the fast mode.

The three clear-link controls hold the first report, 100 m path,
common simulation clock, simulated attempt identifiers and first two
offers fixed. At 1 ns resolution the second mode is robust, robust
and fast for lifetimes 1,849,999,999 ns, 1,850,000,000 ns and
1,850,000,001 ns. With 205 payload bits and two padded data blocks,
the 96-bit header plus three 103-bit blocks take 405 ms in robust
mode and 202.5 ms in fast mode. This moves the boundary to 1.7975 s.
The boundary and the next tick again give robust and fast.

In the matched noise pair the forward noise rises tenfold over
[4, 8) s. Six 204-bit offers leave at odd seconds through 11 s. The
clock and attempt identifiers are ideal inputs. Each decoded payload
counts once over 12 s. Both runs spend 1.584 s transmitting six
264-bit reverse frames. R means robust and F means fast.

| Policy | Modes | Decodes in order | Forward goodput |
| --- | --- | --- | --- |
| StartNoise | RFFRRF | 110111 | 85 bit/s |
| EndNoise | RRRRRR | 111111 | 102 bit/s |

These are deterministic sensitivity cases. The robust choice here uses
more radiated power. No general efficiency ranking follows. In the
separate [burst controls](../../../../../showcases/acousticchannels/CODING.md),
CodePlain, CodePair and CodeTriple decode 000101, 011101 and 010111
respectively. They vary temporal block layout, while the two-band
comparison below holds the byte count and bit allocation fixed.

## Equal power can conceal a fade

The [synthetic profile](../../../../../tests/module/data/bpsk-bands/profile.txt)
uses uncoded BPSK (rate one), 40 payload and 96 header bits, a selected
13,600 bit/s and a 10 ms frame. The 4,160 Hz band centered at 11,520 Hz
splits equally at its center. Treat each half as carrying 68 independent
bits. This is a sensitivity model with selected airtime and curve,
without a physical bandwidth-efficiency or waveform claim.

The flat reference assigns error probabilities 1, 0.5 and 0 at 0,
10 and 20 dB, with linear interpolation in dB and clamped tails.
For each half use the mean linear signal-to-noise-and-interference
ratio (SNIR) over that frequency and time rectangle. If its flat-frame
probability of error is p, success on half as many independent bits
is the square root of (1 − p). Multiply the two successes and take
the complement. The independent [checker](../../../../../tests/validation/acoustic/check_bands.py)
instead multiplies 136 individual bit success probabilities.

| ImportedAcousticPer_1 run | Linear SNIR by half | Expected error probability |
| --- | --- | --- |
| 6, flat legacy | 40, 40 | 0.19897000433601875 |
| 7, flat two-band | 40, 40 | 0.19897000433601875 |
| 8, deep fade | 2, 78 | 0.6226482973260365 |
| 9, shifted interference | 680/81, 680/81 | 0.5379880530862067 |

The checker sums synthetic complex amplitudes at each frequency knot
before squaring. A zero-amplitude echo gives the single-path control.
The faded profile has destructive and constructive combinations.
The runtime imports the resulting effective power gains and interpolates
power linearly. It cannot infer cancellation from scalar path powers.
For a 1 µW source the full-band received power remains 40 pW against
1 pW noise. In run 9 an 80 pW interferer arrives 2 ms into the 10 ms
reception, leaving two tenths clear. No path-specific Doppler or
measured calibration is claimed. See the [qualification limits](empirical-per-qualification.md).

The mobile replay uses the 5 s snapshot for a departure at 9.98 s,
a → b, with hold-last and maximum age 5 s, simulation time in seconds,
east/south/up metres and a 12 s dataset horizon. Missing links fail.
Select frequency-resolved attenuation. Center-only evaluation would
apply the center notch to the entire frame.

## Reproduction and limits

On the local U19/U27 changes over ARDORA cdc19ddc with INET d32fbda9
and OMNeT++ 6.5.0, both modes passed these checks. Feedback uses run 0
and seed set 0. The imported replay uses seed set 42 with receiver
RNG 1. The native fixture checks absolute prediction error within
1e-10, above floating-point accumulation error and far below the
flat/fade difference. It checks one draw per interior decision and
none at endpoints, abort or repeat query. The negative profile
fixture rejects a 137-bit frame before sending.

```sh
source ./setenv
python3 tests/validation/acoustic/check_bands.py
for mode in release debug; do
    python3 showcases/acousticchannels/check_reception_end.py "$mode" || exit 1
    MODE="$mode" tests/run-test tests/module/ImportedAcousticPer_1.test \
        tests/module/AcousticTwoBandInvalidLength.test \
        tests/protocol/janus/JanusEnvironmentalRequest.test || exit 1
done
```

The [JANUS peer check](../janus/coverage.md) uses seed set 0 and
checks 008-50 selection separately. Replacing the faded reference by
the flat value or changing the combined request's expected CRC by
one bit caused the respective release checks to fail.

The [follow-up audit](../../../../../audit/ocean/modems.md) covers
transmitter metadata, the small-probability draw in run 13 and a
separate offline comparison using measured common phase. The measured
series do not change this synthetic receiver.
