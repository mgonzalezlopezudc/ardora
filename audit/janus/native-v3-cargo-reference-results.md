# Direct native version 3 cargo waveform exchange

On 31 December 2026, ARDORA's release sample path and the unmodified reference modem exchanged clean version 3 class 016-00 cargo waveforms in both directions. Each receiver returned the exact baseline and cargo bytes in both cases. The reference receiver reported a valid baseline CRC. The native receiver acquired all 32 preamble chips, with onset at sample 1500 and scale 0.999982 for both reference recordings.

| Cargo | Baseline | Bytes received by each peer |
|---|---|---|
| `ABCD` | `321000000000035c` | `321000000000035c41424344` |
| `ABCDEFGH` | `3210000000000449` | `32100000000004494142434445464748` |

Each transmitter's samples go directly to the other receiver without an intermediate decoder or waveform regeneration. The reference transmitter writes mono 16-bit PCM WAV. The native blind receiver consumes those samples with `referenceV3` enabled and infers the cargo length from the baseline. In the other direction, the native encoder and sample renderer produce samples that are quantized to mono 16-bit PCM for the reference receiver. The script checks the reference transmitter's and receiver's separately reported baseline and cargo against fixed expected bytes, checks the reference baseline CRC, and compares native results outside release-disabled assertions.

Both receivers returned no packet on silence. A separate baseline waveform had one CRC bit flipped before channel coding. Both receivers detected it but returned no valid packet. That control contains no cargo and tests baseline screening. Class 016-00 carries raw cargo with no independent cargo CRC, so a valid baseline CRC does not establish cargo integrity. These cases do not test error correction under noise, other cargo sizes or applications, propagation, timing drift, or hardware.

The reference toolkit is version 3.0.5 at clean commit `f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415`. Its transmitter and receiver SHA-256 values were `be5b387f9df94c52bd5182efdabfbdd50d67832abb3bb096c4ee37a95251ade0` and `28b27641514a55979cf4c6183ab66575f59611f1ee1f2caaa9390c2729cd8cd9`. ARDORA was at `71a67e5df609425487d9fc1965523a6f80e056d6` with local changes, including the v3 cargo implementation. The loaded release library SHA-256 was `2fb22c3063a65b7550be475334df268f165a9526fbb6eada8317e8febf61b562`. The script verifies that these binaries do not change during the experiment. Both sides used preset 1, 48 kHz mono PCM, 11,520 Hz center frequency, 4,160 Hz available bandwidth and 300 samples per 6.25 ms chip. Each reference process has a 30-second timeout and each native fixture invocation a 120-second timeout.

Reproduce after installing the pinned toolkit as described in [reference-results.md](reference-results.md) and building ARDORA and INET in release mode. The destination must be new and under `out/`.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora \
  python3 -B audit/janus/native_v3_cargo_exchange.py out/janus-v3-cargo-direct/replay
```

The script saves samples, logs and a JSON report. It requires NumPy and SciPy, OMNeT++, the release libraries and the installed reference binaries.
