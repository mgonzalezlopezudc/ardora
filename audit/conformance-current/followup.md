# Follow-up on 63 partial requirements

The [decision table](followup.csv) tracks the 63 partial requirements at
`9f4ea19e`. The [tests and model changes](https://github.com/mgonzalezlopezudc/ardora/commit/64367f58)
bring 16 of them within the selected coverage scope. Four others gained
stronger checks and 43 retain their earlier limits. The
[comparison ledger](expansion.csv) describes the observations, and the
[requirements ledger](requirements.csv) gives editions, clauses and roles.

| Selection | Previously partial | Now covered within scope | Still partial |
|---|---:|---:|---:|
| P1 | 1 | 1 | 0 |
| P2 | 26 | 10 | 16 |
| P3 | 35 | 5 | 30 |
| V64 | 1 | 0 | 1 |
| Total | 63 | 16 | 47 |

## What changed the decisions

**V54, terrestrial priority.** A ship hears the same satellite burst at
125.598 s in four duplex cases. At 130 s the application must have the
segment in the clear and expired cases. It must have no segment when the
decoded shore grant reserves either upper-band data or the upper reply
channel. Checking the radio start prevents an absent satellite transmission
from passing the suppression cases. The ship now declines the conflicting
pair C reception. It cannot silence the satellite. The test scripts a
grant, so successful delivery of competing terrestrial traffic and harmful
interference remain separate questions under V55.

**AIS.** A25 and A26 distinguish a fully blocked interval, one legal slot,
renewal by the original station and a second sender without a matching
base report. A30 exposed a Class B SO position sent in slot 15767 after
announcing 15756. For autonomous reporting intervals over 30 seconds the
scheduler now honors the announced slot after the two polled replies.
A32 moves the pulse edges by a single simulation tick. A37 verifies
resumption in six original windows after a repeated quiet command.
A42 pairs Message 23 encoding with a rate change for Class A and two
Class B controls.

**ASM.** V14 and V21 distinguish original traffic from retries. A limit
of 50 applied to their sum would wrongly reject the mixed case with
30 original and 22 retry slots. V15 measures silence from the end of
the last block under three loads. V16 checks the actual recipients of
broadcast and addressed traffic in one run. V23 checks the reservation
frequency, repeated block boundaries, renewal, expiry and deferred access.

**Terrestrial VDE.** V37 checks each lower tier as the only addition to
seven free slots. V38 distinguishes giving up early from exhausting the
last opportunity. V43 combines five controlled choices with 30 ordinary
exchanges. V53 checks both incumbents once per second during overlap and
delivery under the new authority after exit. These results have the
sampling and configuration limits stated in the ledger.

## Why V64 remains partial

The new opt-in radio observation uses received scalar power, relative
arrival times and configured SS0 or SS1 training sequences. It emits a
code mask at reception end. The control runs distinguish two isolated
signals, simultaneous distinct codes, reuse of one code and rejection at
a higher threshold. The default correlation setting of zero leaves the
observation disabled. The transmitter defaults to SS0.

The radio assumes aligned phase and corrected carrier frequency. It
does not reconstruct a noisy waveform or use the mask to decode payloads.
A separate unit test superposes four preambles with two codes at two
known offsets of ±1/64 cycle per chip. Two frequency searches recover
the four combinations. Wrong-frequency and cancellation controls test
false detections. Claiming four independent systems would require a
receiver that can find the offsets from the received signal, distinguish
the sources and demonstrate acquisition in a specified operating range.

## Remaining work by kind

* **Protocol scenarios.** Prioritize ASM candidate ordering, initial
  multiblock selection and replenishment (V07, V08, V10), simultaneous
  grants and congestion fallback (V36, V39), and a duplicate arriving
  near the repeat deadline (V19). The 1300-second V19 observation
  verifies exactly one delivery but sends the repeat early.
* **Observability.** B20 checks submitted bundle destinations at the
  primary block field, record lifetimes and a local report. Other
  retention constraints could survive unseen. A02 needs an observable
  decision at the 40-second boundary. A54 needs a distinguishable stale
  acknowledgment. V52 checks every forced index and payload, leaving
  the ordinary draw distribution open.
* **Profile choices.** B05, B06, B15, B16 and B23 involve unsupported or
  optional bundle profiles. V22, V46 and V62 concern additional repetition,
  link or terminal modes. Decide which profiles to offer before treating
  these gaps as defects. The table gives the remaining per-ID limits.

## Review and execution scope

Fresh-context reviewers used test sources, fixtures, helpers and the
selected standards. The review covered the preceding additions including
JANUS, then focused on the 18 changed or added test files and two tests
whose comparisons changed through shared helpers. The
[fixture review](followup-review.csv) maps those 20 paths to the checks.
Production diagnosis and corrections were separate. After independent
review the coordinator tightened the quiet-period check, bundle field
position, ASM frequency and load observations, and the independent RAC
candidate map. Those edits received local review and replay.

All 404 native paths passed separately in debug and release on the rebuilt
libraries. The [fixture index](tests.csv) records the selections and
digests. All 19 supplemental DTN cases passed in each mode. The full
replay checks execution. The independent follow-up did not repeat the
entire earlier per-file review of unchanged fixtures.
