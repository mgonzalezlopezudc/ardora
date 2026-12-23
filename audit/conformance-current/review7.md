# Timing, queued traffic and satellite reception

**A02 and V48 are covered for the selected profiles.** V42, V18, V55,
V62 and V64 remain partial. The [coverage ledger](requirements.csv)
records each decision. Two queued reservation comparisons still fail
in each build mode.

This follow-up separates the implementation investigations for V42,
A02 and V18 from the satellite review, which uses only tests, radio
observations and standards. The baseline was `899d3bb1`.

## V42 • Last terrestrial candidate

At 7.2 s, zero-based rank 68 of 69 chose offset 234, slot 504 at
13.44 s. A diagnostic trace showed that AIS 1 became unavailable
because shore station 244000001 was within 120 nautical miles.
AIS 2 and both ASM channels remained free. A reservation can exclude
a slot even when no packet is on the air at that instant.

The ship receives AIS Message 20 at slot 379, after the draw.
The second reservation has offset 125 and covers one slot. Adding
379 and 125 identifies the selected slot independently of the MAC's
availability query. Runs 75 and 76 repeat the same draw with the shore
at 0 m and 400,000 m, respectively. The ship is at 400 m. Both hear
the booking. Only the near case excludes the slot.

The short access procedure checks eligibility both when choosing
and when using a slot. With the new exclusion it drew again at offset
235 and transmitted at 251. With the distant shore it used 234. Requiring immediate transmission would
defeat the equipment coordination check (M.2092-2, Annex 4 §§4.21,
4.25). The ranks, slot numbers and retry draw are fixture observations.

## A02 • AIS source lifetime

Report planning and periodic updates could leave an expired source
selected until after the next transmission. The MAC now schedules
reselection when the older of two qualifying base reports reaches
40 seconds. At the same instant, normal arrivals run before expiry
and access runs afterwards. The synchronization fixture checks both
sides of expiry and the state actually sent over the air.

## V18 • Queued ASM broadcasts

The two 65-byte requests have separate application identifiers. Each
uses two blocks with counters 2 and 1. The finite broadcast encoder
rejects reservations beyond the remaining blocks. Table 20 of
M.2092-2 requires unused reservations to be zero. A completed chain
of three occupied slots incurs three seconds of quiet at low load
(Annex 3 §5.3.1). This explains why adding a reservation to the last
block would be the wrong fix for this fixture. An earlier block could
still announce additional traffic under Annex 3 §§6.4 and 7.4. The test reads the
five octets before the CRC independently, then checks every booking
against actual radio transmissions. The two stricter diagnostics ask
whether either block announced the second request. Neither coding
mode did. This is a gap against a recommendation.

## V48 • Concurrent downlink histories

The satellite submits two 3,000-byte messages at 64 s. The second
ship joins one subframe later. During overlap the two use logical
channels 3 and 4. In run 8 the fixture suppresses fragment 1 for the
first ship and fragment 3 for the second. Run 9 exchanges those losses.
Fragment numbers start at zero.

For each ship the test compares the allocation, data and acknowledgment
times with Figure 52. It checks all three raw loss masks in Message 29
against that ship's reception history (Annex 5 §§3.10.10 and 3.11,
Table 80). With one fragment per subframe, the current mask is
`0xfe` on reception and `0xff` on loss. A retry must reproduce the
lost bytes. Each ship must receive its own application data exactly
once. Both runs passed in both modes. The earlier cases still check
missing replies and retry exhaustion. Together these cover the selected
downlink requirement. The assignment order is specific to this scenario.

## V55 • Weak terrestrial reception

The test sends 89 terrestrial frames over the first satellite data
burst. A separated-frequency control retains the satellite traffic.
A terrestrial-only control removes it. Each cell below counts correctly
decoded terrestrial acknowledgments at the monitor.

| Range | Terrestrial transmit power | Same frequency | Separated | Terrestrial only |
|---|---:|---:|---:|---:|
| 1 km | 12.5 W | 89 | 89 | 89 |
| 1 km | 0.8 µW | 0 | 0 | 0 |
| 1 km | 1.6 µW | 0 | 89 | 89 |
| 10 km | 12.5 W | 89 | 89 | 89 |
| 10 km | 80 µW | 0 | 0 | 0 |
| 10 km | 160 µW | 0 | 89 | 89 |

Only the upper weak pair isolates an additional loss caused by
co-channel satellite traffic. The lower pair already fails without
satellite data. The satellite also repeats its data once in each
co-channel case. The test checks the acknowledgment and repeated bytes.

The powers bracket the observed decoding transition with a monitor
configured for −109 dBm. They are experimental settings. The counts
do not establish a general harmful-interference criterion or compliance
with the elevation-dependent power flux density mask. Annex 6 §4
remains partially covered.

## V62 • Paging a simplified terminal

The normal vessel sends capability byte `0x20`. Reducing its power
to 5 W in a diagnostic run did not produce the simplified-terminal bit.
Power alone does not determine the terminal class. Runs 3 and 4
therefore substitute a scripted 5 W response with capability byte
`0x21` under Annex 5 Table 74. Version 2 occupies the upper nibble,
and bit 0 indicates a simplified terminal.

The satellite radio delivers intact responses in both runs. Only
the requested identity completes paging. A different identity leads
to a second query and eventually a no-acknowledgment result. This
checks the satellite's identity handling. Autonomous generation of
the simplified-terminal bit and calculation of channel quality remain
outside the demonstrated behavior.

## V64 • Distinguishing overlapping bulletins

The detector test scans 25 carrier bins and compares the complete set
of (bin, spreading code, delay) triples. All 15 nonempty subsets of
four synthetic arrivals are tested at three frequency offsets. Removing
a signal must remove its own triple even when another signal uses the
same spreading code.

The radio fixture checks four distinct bulletin payloads in isolation.
It rotates the only SS1 signal among four radios, includes an all-SS0
control and removes each radio in turn. Only removal of the sole SS1
transmitter clears the SS1 bit. These observations distinguish each
radio's contribution across runs. A two-bit mask cannot identify four
simultaneous sources within a single run. Annex 6 §5 remains partial.
Decoding all overlapping payloads is a separate question from detection.

## Independent review

Three reviewers examined the initial test changes and the cited
standards without reading the model. Their findings led to a received
Message 20 check, preservation of the queued ASM comparison, per-channel
slot checks, receiver evidence for paging and the radio removal controls.
The final checks use exceptions in both build modes. The implementation
investigations were confined to the first three items. A fourth
reviewer checked the revised test sources. Two scope choices matter for the coverage totals.
A02 treats a report exactly 40 seconds old as expired. V48 covers
one fragment per subframe on the live link. Separate codec vectors
exercise the other mask bits, but a defect in live multi-fragment
scheduling could still pass.

## Replay results

After rebuilding the AIS change, all 404 native fixtures and 19
supplemental DTN cases passed in each build mode. A concurrent change
to the runner interrupted several invocations. Those results were
discarded. Replays used a fixed copy of the runner from `899d3bb1`
where necessary. Each counted run had exit status zero, a named pass,
an aggregate pass and no skips. All fixture digests and selected paths
were checked against the inventory. Project validation also passed
with the updated runner at `d8c31c81`.

The two strict V18 failures per mode are separate from the native
suite. All three AIS expiry comparisons and both near and distant V42
comparisons passed in each mode. The A11 and A23 controls also passed.

## Evidence by fixture

The IDs link to the [test inventory](tests.csv). The line references
identify the principal comparisons. Each listed verdict applies in both
debug and release. The native tests throw on mismatches. The separate
[boundary runner](check-boundary) also requires a matching output line.

| Test ID and runs | Comparison location | Verdict and scope |
|---|---|---|
| 159, 0–11 | M13716AisSynchronizationSourceLoss.test 148–176 | Effective for state on air at base expiry. The test cannot date internal state preparation. |
| 236, 0–13 | AsmMitdmaTestSupport.h 264–279, 352–404 | Effective for transmitted reservations and independent-chain quiet time. Partial for the queued allocation recommendation. |
| 286, 0–76 | VdeTerAutonomousTestSupport.h 198–240, 450–471, 560–574 | Effective for the near and distant controls. A precomputed candidate list could still produce the same draws. |
| 255, 0–9 | VdeSatBulletinTestSupport.h 1987–2086 | Effective for separate losses, ACK histories and retries with one fragment per subframe. |
| 331, 0–17 | VdeSatBulletinTestSupport.h 1015–1051, 1220–1228, 1912–1919 | Effective for the measured reception contrast. The local expected counts allow interference. |
| 264, 0–4 | VdeSatBulletinTestSupport.h 215–242, 642–661, 1719–1723, 1862–1883 | Effective for response identity. A vessel incapable of generating capability 0x21 could still pass. |
| 403, default | VdeSatBulletinDetector_1.test 79–116 | Effective for the four synthetic carrier and delay combinations. |
| 404, 0–9 | VdeSatBulletinTestSupport.h 1545–1615, 1724–1731, 1759–1771 | Effective for the code mask. The receiver could miss an individual same-code source and still pass. |

To reproduce the comparisons, run each fixture through `tests/run-test`
with `MODE=debug` and `MODE=release`. For the two recommendation checks,
run `audit/conformance-current/check-boundary V18-coded` and
`audit/conformance-current/check-boundary V18-uncoded` in each mode.
Append `--observed` to check the independent-chain outcome. The V42
selectors are `V42-last` and `V42-distant`. Their compatibility option
`--observed` repeats the same comparisons and adds no evidence.
