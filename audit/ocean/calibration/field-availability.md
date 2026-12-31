# Screening field recordings for JANUS v4 receiver calibration

**The screened recordings cannot qualify the current Band A PER curve.**
The raw Askö archive contains 52,116 verified v3 baseline transmissions
and zero matching v4 frames. The closest new candidate is SODAC's 1.100 s
medium-frequency reference. Its transmit and receive WAV bundles require
IEEE DataPort sign-in, and even with a matching waveform its documented
trial cannot meet the independent-group precision bound. The
[ASUNA transfer comparison](../deployment/transfer.md) uses directed
availability flags from a different acoustic modem family.

[Machine-readable screen](field-availability-screen.json) ·
[Version and duration inventory](asko-results.json) ·
[Acquisition and held-out verification protocol](janus-field.md)

## Which measurements are available?

The selected receiver represents a 64-bit JANUS v4 baseline of 176 chips
in 1.100 s at 11,520 Hz center frequency and 4,160 Hz bandwidth, without
wake tones or cargo. That fixes the frame for the comparison. The input
statistic is the mean of the linear ratio of signal power to noise and
interference over both the receive window and the band. Eligible failed
attempts include offers the detector missed. [ANEP-87 A v2 §§2.1.1 and
2.1.7–8, Tables I and III](../../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md) ·
[Receiver profile](../../../src/ardora/physicallayer/wireless/janusper/JanusPerProfile.h).

| Candidate | Verified evidence and disposition |
|---|---|
| Askö v1 raw ZIP, 2023 | Confirmed transmissions use packet version 3 and a modem-reported duration of 550.208 ms. Decoder notifications give a usable legacy timing and delivery inventory. The logs do not establish synchronized whole-frame listening or comparable receive statistics for undetected offers. [Publisher archive](https://doi.org/10.17632/8sbvv443wk.1) · [Notification-timing analysis](../heldout/README.md#what-the-actual-modem-recorded). |
| SODAC MF, Austevoll, 2024 | The descriptor lists one 1.100 s MF JANUS transmit waveform per cycle at a sample rate of 96 kHz, with two hydrophones recording the same offer. An authorized raw copy is needed to verify the version, original bytes and receive records. The authors report an MF transmitter clock offset producing apparent Doppler equivalent to about 0.4 m/s, so arrival alignment needs a separate clock check. [Descriptor, Tables III and V, Fig. 3 and note 7](https://doi.org/10.1109/IEEEDATA.2025.3577998) · [IEEE DataPort access and file inventory](https://ieee-dataport.org/open-access/sfi-smart-ocean-dataset-underwater-acoustic-communications). |
| Open Green replay derivative | The Green archive reports channel estimates at 6 kHz from the SODAC trial. It can replay variability inferred from probe signals. It contains neither the MF JANUS offer ledger nor the corresponding receiver outcomes. [Published channel metadata](https://uwa-channels.github.io/channels/green/). |
| SuM tests published in 2024 | The La Spezia configuration includes the matching Band A center and bandwidth. Section III describes an eight-byte application payload carried in JANUS cargo, and Fig. 7 reports aggregate delivery. There is no separate baseline-only denominator or per-attempt receive statistic in the paper. [Montanari et al., §§III and IV.C](https://signet.dei.unipd.it/wp-content/uploads/2024/10/UCOMMS2024_moda_modem-6.pdf). |
| SuM2 tests published in 2026 | The JANUS tests in Table I used Band E at 6.5 kHz bandwidth and eight- or 32-byte payloads in a tank. The March 2026 sea trial used 28 kHz PSK and SSB. Its published delivery counts refer to BPSK, so the trial's sea results cannot serve as a set of Band A JANUS receiver attempts. [Spinosa et al., Tables I and II and §III.B](https://signet.dei.unipd.it/wp-content/uploads/2026/09/SuM2_ucomms.pdf#page=4). |

## Independent groups limit what even a complete SODAC export could prove

Follow the existing 60/40 calibration/holdout split on independent
acquisition groups. With only 80 cycles, treating every cycle as
independent gives 32 holdout groups. Two receivers observe each
transmission, so at most 64 attempts reach holdout. The three-bin test
needs at least 90 eligible attempts. Treating receivers as independent
would count each transmission twice. Treating different cycles from the
same overnight experiment as independent is already optimistic.

For three bins and family alpha 0.05, 32 equally weighted holdout groups
in every bin would yield a simultaneous half-width of
`sqrt(log(120)/(2*32)) = 0.2735`. The required bound is 0.10 before any
observed residual, which takes at least 240 equally weighted independent
holdout groups per bin. Unequal weights reduce the effective group count.
Providing raw files could make it possible to measure a matched waveform,
validate clocks and test a decoder. It would leave the independent
validation margin beyond reach for this inventory.

The existing [field qualification steps](janus-field.md#prepare-the-collection)
still govern any new candidate. Before fitting, establish confirmed v4
transmissions, listening intervals, version and CRC, and separate
calibration and holdout groups. Verify the receive statistic against
independent capture and include the failures visible in transmitter-side
opportunity records. The inventory screen deliberately checks only
available provenance and necessary support, so a feasible count alone
could never approve a receiver. ARDORA's receiver parameters remain at
their existing values.

## Reproduction

Use `--asko-report` for an offline comparison with the recorded inventory,
or `--asko-archive` to parse the original public ZIP. The raw option pins
the publisher's SHA-256 digest before running the existing importer.
The calibration test suite includes the synthetic freeze, fit and evaluate
control, missing and corrupt evidence controls, and a mutation that fails
the held-out equivalence test. Its synthetic results exercise the gate.

```sh
export PYTHONDONTWRITEBYTECODE=1
work=$(mktemp -d)
python3 -S audit/ocean/calibration/screen_janus_field.py \
    --asko-report audit/ocean/calibration/asko-results.json > "$work/field-availability-screen.json"
cmp audit/ocean/calibration/field-availability-screen.json "$work/field-availability-screen.json"
python3 -S audit/ocean/calibration/screen_janus_field.py \
    --asko-archive /path/to/asko-field.zip > "$work/raw-screen.json"
cmp audit/ocean/calibration/field-availability-screen.json "$work/raw-screen.json"
python3 -S -m unittest discover -s audit/ocean/calibration -v
```
