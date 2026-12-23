# Review of the remaining 34 partial requirements

**The missed Class A position report is fixed.** At 23.1 knots the
vessel now transmits in slot 6674 on the turning track. Both the turn
and the straight control pass in debug and release.

Five requirements gained sufficient evidence for their selected scenarios.
The [decision table](round34.csv) gives a comparison and a limit for each
of the 34 requirements. The [fixture review](round34-review.csv) identifies
the test, selected runs, evidence lines and counterexamples. The remaining
29 are 11 P2, 17 P3 and V64. All eight P1 items remain covered.

| ID | Evidence supporting the change |
|---|---|
| A11 | Compare actual report spacing around 14 and 23 knots. At the missed slot require Message 1, countdown six, 229 encoded bits and 237 transmitted bit times. |
| A21 | Check ranked membership and force each of four choices. Compare 128 ordinary seeded transmissions with an expectation of 32 per slot. The Pearson statistic must be at most 16.266 for three degrees of freedom. This screens for large biases. |
| A50 | In the clear run Part B uses slot 13898. After the vessel receives a reservation for that slot it moves Part B. The shore receives both pairs within the required timing bounds. |
| V10 | Remove candidate 2726 by radio. Check that the spare was initially withheld in both runs. When it becomes eligible, require a new query and transmission in 2734. Withhold it throughout and require deferral. |
| V56 | Test all 15 missing-block bits independently. Change the reserved mask bit, retransmission, coding and padding fields separately and recompute the checksum. Strict rejection is a receiver policy. |

## Why the report disappeared

At `96488792` the vessel went from slot 6610 to 6755 without a report.
That is 145 slots at a nominal interval of 75. A separate investigation
of A11 traced the missing opportunity to the frame length check. The
scheduler selected 6674 and the transmitter was idle. Five stuffed bits
brought the encoded length to 229 bits, one above the usual budget.
The report already advertised a countdown. Changing that countdown to
obtain a shorter encoding would change the reservation.

ITU-R M.1371-6 Annex 2, Table 12 and §§3.2.2.8–3.2.2.8.3 describe
the normal four stuffing bits, 14 propagation bits and six timing bits.
For a directly UTC-synchronized Class A station sending one-slot
Message 1, the [change](../../src/ardora/linklayer/ais/AisMac.cc)
allows one bit of local timing error and three bits of accumulated
peer error. With the eight-bit ramp, this leaves at most 230 encoded
bits in a 256-bit slot. The observed transmission leaves 19 bit times.
This split is a modeling decision. The standard does not prescribe
that particular implementation. Other message types and indirect
synchronization retain their previous checks.

[Runs 7 and 8](../../tests/protocol/ais/M13716AisClassACourseChange.test)
are part of the ordinary suite. To isolate either run, use
`MODE=debug audit/conformance-current/check-a11 turn` or replace
`turn` with `straight`. Both also accept `MODE=release`. Above 23 knots
the expected interval is two seconds on both tracks. That pair cannot
by itself test the threshold for detecting a course change.

## What still limits the evidence

* **AIS.** Each busy prefix now requires a matching monitor reception.
  A five-slot announcement starting at 4499 excludes 4501–4503 from a
  competing request after rollover. The competitor transmits in 4504
  even when the announced transmitter stays silent. The sender is
  scripted, so autonomous crossing and increment selection remain open.
  A02 needs an observable source choice within one tick, A09 needs
  waveform samples and A54 cannot distinguish wire-identical replies.
  A23 and A56 need a mobile Message 14 request through the access procedure.
* **ASM.** The load fixture counts emitted bursts. Receiver detection
  could differ. In a separate queued-message probe the first chain used
  2250 and 2442, then the second used 2557 and 2624. Both final blocks
  advertised zero. This trace gives no evidence that one chain reserves
  the next as recommended in M.2092-2 Annex 3 §6.4. The probe was
  exploratory and is excluded from the passing fixture count. Automatic
  AIS repetition and physical modes beyond the tested acknowledgments
  need separate observations.
* **VDES.** A draw timestamp cannot establish when a future slot became
  eligible. Grant replacement and retry at 200 bursts are separate
  experiments. The 24 mask vectors establish bit positions, leaving
  interleaved channel history open. Scripted guard probes bypass terminal
  admission. Terrestrial interference changes the satellite acknowledgment
  from 255 to 254 and causes a repeated fragment in the experiment.
  This measures the satellite side. Harm to a terrestrial receiver remains
  unmeasured. Four simultaneous transmitters produce two acquisition bits
  under code reuse. Identifying four decoded bulletins requires more evidence.
* **DTN.** Ingress, retention snapshots and forwarded bytes distinguish
  removal from retention of unsupported blocks. Snapshot absence cannot
  prove removal of every simultaneous constraint. Refusal of an unprotected
  CRC-zero payload and rejection of reason 8 are local restrictions.
  RFC 9171 permits those encodings. Pre-admission discard and deletion
  during reception have different implications for status reporting.

The missed A11 report was a high-severity finding with high confidence
because the RF gap reproduced in both builds. The remaining limits
describe what a passing test can miss. They do not establish additional
implementation defects. The strongest unresolved comparisons are the
11 P2 cases in the [decision table](round34.csv).

## Verification and independence

The comparison baseline was `96488792`. Independent reviewers examined
test sources and helpers at `3d880980` against M.1371-6, M.2092-2 and
RFC 9171. GPT 6.1 Terra reviewed AIS at high effort. GPT 6.2 Sol reviewed
ASM, VDES and DTN at medium effort. The reviewers did not inspect the
implementation or execute tests. Follow-up review identified the need
for a silent transmitter control and for recording withheld spare queries
in both runs. The coordinator added those checks and verified the final
sources at `79625c97`. The production investigation was confined to A11.

All [404 native fixtures](tests.csv) passed separately in each mode,
including reruns after shared helper and network changes. Nineteen
supplemental DTN cases passed per mode, eight for each TLS check and
three contact refusals. The isolated A11 runs duplicate native coverage.
The inventory, source hashes and project checks passed. This was a
focused review of 20 fixtures, including one changed through a helper.
The remaining fixtures were replayed without a new line-by-line audit.
