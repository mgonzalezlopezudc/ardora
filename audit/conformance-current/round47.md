# Review of the remaining 47 partial requirements

**The Class A turn at 23.1 knots exposed a 145-slot reporting gap in both
builds.** The diagnostic at `96488792` reproduced the gap separately from
the regular suite. The [subsequent review](round34.md) records the fix
and the new native regression.

Thirteen requirements gained sufficient evidence for their selected
scenarios. Four were P2 (A04, V19, V36, V39) and nine were P3 (A05,
A12, A17, B06, T11, V31, V45, V46, V52). The remaining 34 comprise
12 P2, 21 P3 and V64.

The [decision table](round47.csv) gives the observed comparison, source,
clause and remaining question for each requirement open at `bde4b0b7`.
The [fixture review](round47-review.csv) identifies the test and helper
lines behind each new comparison. Coverage applies to the selected
scenarios. It does not certify an implementation.

## A11 requires investigation

ITU-R M.1371-6 Annex 1 Table 1 gives a nominal two-second reporting
interval above 23 knots, including during a turn. In this experiment a
slot lasts 60/2250 seconds. A nominal interval spans 75 slots. The test
allows 20 percent plus 27 milliseconds for timing variation, about
2.427 seconds. That tolerance is a test choice.

| Observation | Result |
|---|---|
| Last ship transmission before the gap | 176.266666666667 s |
| Next ship transmission | 180.133333333333 s |
| Separation | 3.8667 s, or 145 slots |
| Sampled speed from 120 to 190 s | Minimum about 23.11 kn |
| Matched straight continuation and faster 25.3 kn turn | Both passed |

A separate trace of all ship transmission starts found no intervening
burst of another type. The straight control follows the same track up
to 165 seconds. The observation is reproducible and has high confidence.
The severity is high because the gap approaches two nominal intervals.
The measurements do not identify the cause. The next comparison should
vary speed around 23 knots at a fixed turn time and correlate the last
announced reservation with the next actual transmission.

From the repository root, run each command separately. The straight
control passes and the turn fails in each mode. The script substitutes
the track, expected course and encoded speed in a temporary copy
of [fixture 115](../../tests/protocol/ais/M13716AisClassACourseChange.test)
and removes the copy on exit. The full transmission trace and sampled
speed are observations from separate exploratory runs.

```sh
MODE=debug audit/conformance-current/check-a11 straight
MODE=release audit/conformance-current/check-a11 straight
MODE=debug audit/conformance-current/check-a11 turn
MODE=release audit/conformance-current/check-a11 turn
```

## What the seven steps established

1. **ASM access and delivery.** V19 now checks late duplicate suppression.
   The original two blocks return 1190 seconds later. Each of three
   receivers sees both late blocks and delivers only one complete
   message overall. For V10 a late reservation leaves eight of nine
   eligible starts. The ship uses slot 2727. This control cannot show
   replacement below eight. V07 and V08 distinguish eligibility queries
   from the first actual multi-slot transmission. V12 and V18 check
   two queued chains but leave the first selection and any reservation
   linking the two sessions open. V11 and V13 remain indirect.
2. **Terrestrial VDE.** Under competing grants to one vessel, both grants
   arrive and only the original lane carries data and a reply. This adds
   the V36 control alongside AIS priority. V31 follows data and replies
   in duplex operation. For V39 seven queued shore messages cross frames
   using announcement slots. Annex 4 §4.22 permits fallback to random
   access under congestion. Continued use of announcement slots is valid.
   V42 dates a random draw, which cannot reveal when a candidate was first
   admitted. V48 and V51 need separate channel histories or a grant change.
3. **AIS.** The 15 decisions include the A11 finding. A04 follows the
   mobile semaphore cadence through hold and release. A05 compares two
   shifted clock origins, one announcing 2249 and the other 0. A12 checks
   the unavailable speed code and the return to three-minute reports.
   A17 sweeps all 75 positions on each full entry window separately and
   matches them to transmitted reports. A21 explicitly requires equal
   probability, which forced choices cannot establish. A33 and A50 add
   phase and receiver checks. The table separates inaccessible events,
   missing traffic inputs and indistinguishable acknowledgments.
4. **DTN and TCPCL.** Retain the restricted bundle profile. B06 checks
   null-source flag validity independently of anonymous origination.
   A valid five-field CRC-zero payload is unsupported in the plain profile.
   A missing required checksum is malformed. B05 also has a protected
   positive control. B15, B16 and B23 retain the current reporting limits.
   For B20 the subject record is absent one tick after report submission.
   This does not expose every retention constraint. See the TCPCL result below.
5. **Remaining VDES boundaries.** V45 and V46 cover default Link ID 20
   even when 21 is advertised. Annex 5 §3.5.4 makes use of additional
   IDs optional. V52 matches all 37 forced indices and 64 ordinary draws
   to radio starts and received bytes. The ordinary draws must span both
   sides of index 18. V56 varies 15 acknowledgment bits independently.
   V24 and V62 preserve a simplified-terminal capability bit through a
   round trip. A live simplified terminal remains untested. V22, V47,
   V55 and V58 retain the limits recorded in the table.
6. **Four-source acquisition.** The [detector fixture](../../tests/unit/VdeSatBulletinDetector_1.test)
   searches 25 frequency bins without being told which four are occupied.
   A bin is 1/384 cycles per chip. The expected bin, code and delay tuples
   are (−11, 1, 2), (−4, 0, 49), (3, 0, 21) and (9, 1, 67). Each
   capture must yield exactly those four peaks, including when the inputs
   are one eighth of a bin off center. Silence and cancellation must
   produce none. V64 remains partial because the integrated radio test
   covers two codes. Four independent radios and their decoded payloads
   have yet to be demonstrated.
7. **Independent review and replay.** GPT 6.2 Sol at medium effort and
   GPT 6.1 Terra at high effort reviewed test sources and standards in
   fresh contexts. The focused review covered 21 edited fixtures and one
   unchanged fixture affected by a shared helper. The review snapshot
   was a local snapshot (`ea8d8eef`). Subsequent changes tightened radio
   observations, payload and identity checks, draw diversity, closure
   and deletion checks, and added the duplicate length experiment.
   The final replay includes those refinements. They did not receive
   another independent review. The full suite was rerun, while the
   independent source review was limited to the selected fixtures.

## T11 and the transfer length

[RFC 9174 §5.2.5.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.5.1)
prohibits multiple Transfer Length items. Case 48 of
[fixture 179](../../tests/protocol/dtn/BundleTcpSession.test) duplicates
the correct 13-byte item in the START segment. The receiver refuses
transfer 0 with Extension Failure before accepting the ten-byte prefix.
This reason is a profile expectation for duplicates. The RFC prescribes
Not Acceptable for a different error, when the received data length
disagrees with a single declaration. Cases 38–40 distinguish equality,
shortfall and excess.

The test also sets reserved flag bits on unknown optional and critical
items. It checks continued delivery for the former and Extension Failure
for the latter. The clean termination controls wait for peer closure.
In case 43 the continuation has no extension field. Inserting a list
there corrupts the segment length. A connection reset after termination
is tracked separately from clean closure under
[§6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-6.1).

## Validation

At test revision `96baf3c3`, the [fixture index](tests.csv) records 404
native passes in each build mode. The [supplemental checks](README.md#execution-evidence)
add 19 passes per mode. The A11 diagnostic failed in each mode and is
excluded from both pass counts. Changes to shared test helpers triggered
replays of dependent fixtures. The counts include each final path once
per mode. An earlier release run of fixture 262 returned a nonzero exit
status. Both subsequent release runs passed. The original cause was
not established. Project checks passed. The black-box review used test
code and standards only. No ARDORA implementation changes were made.
