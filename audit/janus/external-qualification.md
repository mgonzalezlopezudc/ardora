# Independent JANUS samples and field qualification

No independent packet-version-4 waveform or field outcome collection was identified for the bound Band A baseline. The native WAV harness below prepares a repeatable comparison when such a sample becomes available; it does not itself establish interoperability or field performance. The version 3 reference exchange and measured-channel replay are documented separately in [reference-results.md](reference-results.md) and [measured-results.md](measured-results.md).

The [EvoLogics announcement](https://www.evologics.com/news/evologics-modems-supporting-janus-and-swig-interoperability-standards) describes JANUS support, but does not specify the packet version, a downloadable test vector or an exchange with ARDORA. The [NTNU JANUS modem project](https://github-wiki-see.page/m/Majaafa/NTNU_COM_JANUSxSDM/wiki) reports communication between EvoLogics and Subnero systems, without establishing the packet version or providing an independently verified v4 WAV in the material screened. The [La Spezia field trial](https://www.mdpi.com/2079-9292/15/2/358) reports JANUS transmissions and limits the generality of its dataset; the published profile and available aggregate outcomes do not satisfy the bound baseline acquisition. The [Askö experimental dataset](https://doi.org/10.17632/8sbvv443wk.1) was checked in the [field acquisition review](../ocean/calibration/janus-field.md): its confirmed frames are version 3. Product claims, experiments with other profiles, and a peer's self-description are not independent v4 interoperability evidence.

## Replay one hydrophone channel

The [SODAC dataset](https://ieee-dataport.org/open-access/sfi-smart-ocean-dataset-underwater-acoustic-communications)
offers transmitted waveforms and receiver recordings. The [experiment descriptor](https://arl.nus.edu.sg/wp-content/uploads/2025/07/Descriptor_The_SFI_Smart_Ocean_Dataset_for_Acoustic_Communications_SODAC.pdf)
identifies a JANUS transmission in `LF_R1_cycle50.wav` around 135–139 s.
IEEE DataPort requires login to download the archives. The packet version,
exact transmitted bytes and compatibility with the modeled grids remain
unverified. A field test requires matching the recording to independent
transmission metadata before running the decoder.

[Field replay](field_native.py) reads one zero-based channel of an integer
PCM WAV at 8, 16, 24 or 32 bits. Select one dominant packet with a window
of at most 20 seconds. Resampling to the selected grid must yield 19,200
to 1,000,000 samples. The native receiver searches the excerpt without
the expected bytes or an arrival time. The wrapper compares the full result
and records the input SHA-256, source frames, grid, onset, hits and bytes
in `report.json`. A mismatch returns status 1.

Reproduce the v3 control with the four-byte WAV from the [cargo exchange](native-v3-cargo-reference-results.md),
using a fresh output directory.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora python3 audit/janus/field_native.py \
  out/janus-v3-cargo-direct/replay/4/reference.wav out/janus-field-control \
  --channel 0 --start 0 --duration 1.6625 --band A --reference-v3 \
  --expected 321000000000035c41424344
```

The reference WAV returned all twelve bytes and 32 pilot hits. A 96 kHz
copy returned the same bytes and failed comparison against a deliberately
different final byte. A local v4 baseline WAV returned `4201020000000011`
with 32 hits. These are replay controls. No independent v4 transmitter or
acoustic field recording participated.

## Receive an independent recording

Use a new, empty output directory on the SSD and an installed ARDORA build. The source must be mono uncompressed signed 16-bit PCM, 48 kHz, between 1.1 and 60 seconds, containing one dominant Band A frame. Supply the entire expected frame as lowercase hexadecimal, recorded independently of the decoder under test. The blind receiver searches without a supplied onset or chip count. Its current supported framing and acquisition limits apply; a failed decode can reflect those limits, a profile mismatch, or an incompatible signal and does not by itself identify the cause.

```sh
python3 audit/janus/external_wav.py peer.wav 4201020000000011 out/janus-peer-01 --mode release
python3 -m unittest discover -s audit/janus -p test_external_wav.py -v
```

The example bytes are a frozen ARDORA control, not a claim about a peer's transmission. The tool records the source WAV SHA-256, expected and actual bytes, native onset, scale, preamble hits and build mode in `report.json`. It returns 0 only for an exact match; a mismatch, including no recovered frame, returns 1. It refuses to overwrite an existing output directory. Capture the build revision, native library identity, peer make, firmware, packet version, configuration, original source, rights, acquisition chain, expected-byte provenance, and test date alongside the report. Pin the source before decoding. A hash protects identity of bytes, not the truth of their provenance. The native test and raw converted samples are retained in the output directory.

An exact receive match demonstrates only the tested direction and waveform. For a meaningful interoperability claim, also transmit an ARDORA waveform to the independent peer, retain its decoded bytes and software/firmware logs, and test multiple baseline and supported cargo cases plus wrong-version, corruption and no-signal controls. Verify the peer's framing and profile independently. Do not select only successful recordings or infer reverse-direction compatibility from a successful receive.

## Field outcome evidence

A recording of a decoded frame is not a field packet-error measurement: lost transmissions and receiver eligibility are missing. The existing [field acquisition and staged checker](../ocean/calibration/janus-field.md) specifies scheduled offers, complete receiver windows, calibrated whole-frame signal-to-noise-and-interference ratio, independent groups, predeclared bins, blind holdout, evidence hashes and precision criteria. It counts no detection, invalid frames and wrong frames as failures among eligible attempts, and blocks missing evidence. The checker can ingest independently adjudicated outcomes; this WAV harness does not infer a detector's state or automatically generate those outcome records. Its blind result must be reconciled with independently recorded transmit bytes, clocks, receiver states and measurement evidence under that protocol. A fit or passing synthetic control is not field calibration.

## Generate a native offer for a peer

Run the following from the configured checkout. Keep the peer's receive log
and decoded bytes alongside the generated WAV and library digest.

```sh
python3 audit/janus/native_offer.py 4201020000000011 out/janus-peer-offer
python3 audit/janus/external_wav.py out/janus-peer-offer/offer.wav 4201020000000011 out/janus-peer-loop
```

The native control recovered all eight bytes at sample 1,500. A separate
control recovered the 12-byte chat at sample 2,408. The pinned version 3
reference receiver triggered detection on the native v4 offer but reported
no packet. These controls verify the harness. Independent version 4 exchange
and field calibration remain open.
