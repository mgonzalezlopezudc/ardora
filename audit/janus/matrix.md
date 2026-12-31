# Native synthetic qualification matrix

The [runner](matrix.py) synthesizes recordings independently in Python.
The [native adapter](Matrix.test) sends each recording to two receivers
in the installed release library. Both use the same tone grid, Doppler
compensation and tracking, with equalization and cancellation off.

* Bounded acquisition knows the 176-chip length and searches the first
  four chips. Its outcome compares the recovered bytes before MAC checks.
* Autonomous acquisition receives 16-chip blocks with 80 silent chips
  before the recording and zero padding through chip 320. It scans for
  preambles at the default 0.12 threshold and infers length from the
  header. A match requires exactly one delivery with the expected bytes.
  Late candidate decisions can still be pending at the cutoff.

Each band uses four seeds per condition. A–E use first-bin and spacing
pairs of 59/160 Hz, 62/80 Hz, 84/100 Hz, 75/160 Hz and 99/250 Hz,
respectively. The sampling rate is 300 times the spacing. The frozen
baseline starts at sample 300–303 of each recording. Each rectangular
chip has unit peak amplitude. SNR is the ratio of sinusoid mean-square
power (0.5) to per-sample white Gaussian noise variance. In-band acoustic
SNR would use a different noise bandwidth.

The SNR sweep holds the source stationary. Each other impairment uses
+6 dB SNR. Mobility varies the time and frequency scale sinusoidally by
±0.5% over a frame. Multipath adds one copy delayed by 150 samples at
0.6 amplitude. Interference adds a unit-amplitude tone at grid bin 13.
Negative controls use noise alone or only the 32-chip preamble in noise.

## Reproduce the comparison

Build ARDORA in release mode, then run this command from the checkout.

```bash
.agents/skills/ardora-simulation/scripts/with-ardora python3 -B audit/janus/matrix.py
```

The runner compiles the adapter, exchanges recordings under
`out/janus-matrix/` and replaces [matrix-results.csv](matrix-results.csv).
It checks the number of decisions, clean recovery and negative controls.
The first outcome, onset, scale and hit count refer to bounded acquisition.
The final three columns report autonomous outcomes, triggers and rejections.
A false trigger starts an unwarranted candidate. A false alarm in the
outcome column means a negative control produced a packet.

## Observed release run

The installed `src/libARDORA.so` had SHA-256
`b08fff1fcc867b39e9eb78f9493aa61475924da4381b774c535a28438a6c76c8`.
Each cell gives exact matches out of four trials for bounded / autonomous
acquisition.

| Condition | A | B | C | D | E |
|---|---:|---:|---:|---:|---:|
| Clean | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| −21 dB | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| −18 dB | 1 / 0 | 2 / 0 | 0 / 0 | 1 / 0 | 1 / 0 |
| −12 dB | 4 / 0 | 4 / 0 | 4 / 0 | 4 / 0 | 4 / 0 |
| −6 dB | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| 0 dB | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| +6 dB | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| Mobility | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| Multipath | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |
| Interference | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 | 4 / 4 |

Bounded acquisition recovered 165 of 200 frames. Autonomous acquisition
recovered 140. The largest difference occurred at −12 dB, where the
autonomous detector missed every frame. Four repetitions per cell and
one baseline cannot establish a field error rate or reliably rank bands.
The recordings omit network contention and real propagation measurements.

Neither receiver returned a different frame or delivered a packet on the
40 negative controls. The autonomous detector made zero triggers on the
20 noise-only inputs. It triggered once and rejected the candidate on
each of the 20 preamble-only inputs. All 60 autonomous misses had zero
triggers, locating the loss at acquisition. Even clean data occasionally
resembled a preamble. The 20 clean inputs generated 47 triggers, 20
deliveries and one rejection by the cutoff, leaving 26 candidates pending.
These short controls cannot estimate a false-alarm rate for continuous use.
