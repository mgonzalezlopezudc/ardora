# Direct native version 3 waveform exchange

ARDORA's release sample path and the unmodified reference modem exchanged two clean version 3 baseline waveforms in both directions on 31 December 2026. Each receiver returned the exact eight transmitted bytes. The reference receiver also reported a valid CRC. The native blind receiver acquired all 32 preamble chips, with onset at sample 1500 and scale 0.999982 for both reference recordings.

| Application data | Reference transmit and native receive | Native transmit and reference receive |
|---|---|---|
| Zero | `3210000000000055` | `3210000000000055` |
| `0x123440` | `321000001234404b` | `321000001234404b` |

This exchange sends each peer's samples directly to the other receiver without an intermediate decoder, packet conversion or waveform regeneration. The [cross-version experiment](native-reference-results.md) used a packet bridge. The reference transmitter writes a WAV file. The native receiver consumes its PCM samples with blind acquisition and `referenceV3` enabled. In the other direction, the native encoder and sample renderer produce samples that are quantized to mono 16-bit PCM before the reference receiver reads them. The reference transmitter's reported packet and the reference receiver's packet bytes and CRC are checked explicitly. The native result is compared outside release-disabled assertions.

Both receivers returned no packet on same-length silence. A separate Python-generated v3 waveform had one CRC bit flipped before channel coding. The native receiver acquired 32 preamble chips but returned no frame, while the reference detected the waveform and reported no valid packet. This checks CRC screening on a clean waveform. Each reference process has a 30-second timeout and each native fixture invocation a 120-second timeout. The earlier reference receiver stall with a different invalid CRC bit remains unexplained. The successful control does not resolve it.

The reference toolkit is version 3.0.5 at clean commit `f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415`. Its transmitter and receiver SHA-256 values were `be5b387f9df94c52bd5182efdabfbdd50d67832abb3bb096c4ee37a95251ade0` and `28b27641514a55979cf4c6183ab66575f59611f1ee1f2caaa9390c2729cd8cd9`. ARDORA was at `71a67e5df609425487d9fc1965523a6f80e056d6` with local changes, including the v3 implementation. The loaded release library SHA-256 was `1b553aacb8fd1b0bab621f5f86dd627df5d90dfa0ab97c8ecec9d50876111820`. The script verifies that the binaries do not change during the run. Both sides used preset 1, 48 kHz mono PCM, 11,520 Hz center frequency, 4,160 Hz available bandwidth and 300 samples per 6.25 ms chip.

Reproduce after installing the pinned toolkit as described in [reference-results.md](reference-results.md) and building ARDORA and INET in release mode. The destination must be new and under `out/`.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora \
  python3 -B audit/janus/native_v3_exchange.py out/janus-v3-direct/replay
```

The script saves the samples, logs and a JSON report. It requires NumPy and SciPy, OMNeT++, the release libraries and the installed reference binaries. These two examples cover baseline-only frames with no cargo, noise, propagation, timing drift or physical hardware. Broader interoperability and field performance remain unverified.
