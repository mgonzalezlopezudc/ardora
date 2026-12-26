# What the current native checks can detect

Three changes that previously passed the AIS tests now cause failures.
Omitting a bad frame could masquerade as correct rejection in two fixtures.
The regional recorder check accepted a count of 10 when it expected 1.
The revised checks require the bad bits at the receiver and compare the
complete recorder output.

## Scope of the review

The [earlier index](tests.csv) identifies 405 fixtures. All 405 SHA-256
values match the files at `cd91aefa`. At `fe78e844`, 34 files had changed
and two had been added. Three reviewers examined the 28 changed AIS
files in separate groups. A separate review covered the other eight files.
The revisions below also change Class A entry, optical gain, gateway
expiry, DTN recovery and the terrestrial VDE acknowledgment window.
Two new AIS fixtures cover fleet entry and local reservation visibility.
One integrated VDES fixture follows all three ships through overload.
Three [long simulations](../../tests/resilience/README.md) run separately from the regular suite.
The [refresh table](fixture-refresh.csv) identifies the resulting 47
paths, their selections, the observed behavior and the remaining limits.
The other 366 fixture files still match the earlier index.

This review covers the differences and targeted counterexamples. It
retains the [original requirement decisions](requirements.csv) for their
recorded profiles. A successful replay cannot extend the 170 covered
requirements to new profiles. Uncoordinated sharing (V55) remains partial.
The exact recorder vectors are local regression references. They cannot
resolve U01 without the licensed NMEA definitions.

## AIS receivers and responses

The [scripted transmitter](../../tests/protocol/ais/fixture/ScriptedAisRadio.ned)
replaces the unused listening branches of traffic generators in 22 fixtures.
It forwards the same transmit input to a scalar AIS transmitter with an
eight-bit ramp, or three bits when carrier sensing is selected. The vessel
or shore station under test keeps its own receivers. The daily report test
uses a separate transmitter only for the two blocking cases. Successful
outcomes do not establish that every internal event occurred in the same order.

| Deliberate change in an isolated copy | Prior release result | New comparison |
|---|---|---|
| Omit the bad command at 130 s and keep the good one at 180 s | Passed | [Both command bit strings](../../tests/protocol/ais/M13716AisCrcRejectedCommands.test) must leave the receive radio in order, without a radio error. Only the valid command reaches the decoded report observer. |
| Omit the damaged Message 8 while preserving all good traffic | Passed | [All six radios](../../tests/protocol/ais/M13716AisBinary8ApplicationReception.test) must deliver the exact damaged bits once to their respective MACs. |
| Change the unsupported-band count from 1 to 10 | Passed | [The recorder comparison](../../tests/protocol/ais/M13716AisGmskRetune.test) requires a single matching scalar with value 1 and two complete channel B sentences, including checksums and line endings. |

## Sustained AIS reporting and VDES interference

At `aea1abb2` the [Class A entry test](../../tests/protocol/ais/M13716AisClassAEntry.test)
accepted a copy of the observations that kept just one Message 1 per
channel per minute after the first three minutes. This removed 8,065 of
8,977 radio observations in the eight hour-long runs. The
[revised comparison](../../tests/protocol/ais/class-a-autonomous-access.md#following-a-position-report-for-an-hour)
rejected the same thinning procedure in debug and release. Removing one
shore receipt in release also failed at the expected slot.

The stricter test exposed a scheduling defect. In the 14 m/s run with
seed 5, slot 26869 announced slot 29126. The ship departed on the same
channel at both 29114 and 29126. The original scheduler could move a
renewal beyond its selection interval, then schedule an extra report
before the promised slot. The [Class A MAC](../../src/ardora/linklayer/ais/AisMac.cc)
now keeps renewals inside the nominal window. A later shore reservation
reopens the affected window. A voyage announcement can no longer consume
the communication state needed to renew a reserved position.

The corrected release traces contain 8,498 position departures including
entry and 8,486 matching shore receipts. The shore was transmitting in
the other 12 slots. The test derives expectations from the schedule and
observed transmissions. These totals describe the eight selected runs.

The [Message 8 fixture](../../tests/protocol/ais/M13716AisBinary8Itdma.test)
also exercises an exhausted selection interval. An intermediate change
added a one-second retry delay and shifted the seeded Class A control
from a 15-slot to a 52-slot increment. Replanning at the blocked slot
preserved the original 15-slot increment, last-slot conflict and 229-bit
oversized carrier. The fixture and its inputs remain unchanged.

The [V55 checker](../../tests/protocol/vdes/check-uncoordinated-sharing.py)
now requires the exact lost message IDs for the [recorded link settings](v55-uncoordinated.md#terrestrial-delivery).
The prior checker accepted a copy of the release log with every missing
terrestrial receipt restored at its radio end time. The revised checker
rejected all 56 restorations together and each one independently.
These comparisons detect changes in the modeled receiver. V55 remains
partial for other link budgets and uncoordinated operation.

## Independent optical comparison

The [OptoCOMM fixed-modem sea trial, section V-A and Table II](https://arpi.unipi.it/retrieve/handle/11568/958765/400481/OptoCOMMcomplete_4.pdf#page=7)
reports received signal powers of −11.5, −22.4 and −27.0 dBm at 2.5, 5 and
7.5 m. The 10 m signal power was estimated and is excluded. These are signal
levels, separate from the reported background illumination.

For an aligned far-field link, ARDORA multiplies inverse-square spreading
by exponential extinction. Doubling the distance from 2.5 to 5 m accounts
for 6.021 dB of the 10.9 dB drop through spreading. Assigning the remainder
to a single extinction coefficient gives 0.44941 per metre. The
[optical fixture](../../tests/unit/OpticalPathLoss_1.test) uses that coefficient
and the 5 m level to project the 7.5 m power from the ratio of two simulated
gains. The beam angle and aperture cancel. A reference area of 1 cm² keeps
all three distances within the model's far-field domain.

The projection is **−30.80 dBm, 3.80 dB below the reported level**. This
is a retrospective check at a distance omitted from the fit, within one
campaign. Variable conditions and alignment could affect that difference.
There is no independent deployment sample or acceptance tolerance here.
The fixture guards the numerical calculation. It cannot certify optical
packet loss, receiver sensitivity or a modem error curve.

## Deliberate implementation faults

All four unchanged control fixtures passed in each mode. The same fixtures
detected all five individual faults in both builds. A detection requires the
expected diagnostic and a nonzero harness exit. A compilation failure, a
generic exception or a skipped control cannot qualify. The
[reproduction commands](../../tests/maritime/README.md#check-whether-a-defect-is-detected)
use private copies of the ARDORA build. No production source edits are
needed in the checkout.

| Changed behavior | Observation that rejected it |
|---|---|
| Schedule the JANUS repeat 1 ns late | [Scheduled service](../../tests/protocol/janus/JanusScheduledService.test) rejected the departure times in its first case. OMNeT++ stopped the remaining cases on this failure. |
| Keep the last of two equally strong satellite preamble peaks | [Bulletin detector](../../tests/unit/VdeSatBulletinDetector_1.test) rejected the winner at the exact threshold. |
| Flip the low bit of the first VDE payload byte | [Gateway](../../tests/protocol/maritime/MarineVdeTerGateway.test) could not match the radio payload to a source observation in cases 0, 2, 4 and 6. |
| Report success after exhausting acknowledgment retries | The gateway rejected the sender result in case 6 despite repeated shore receptions. |
| Multiply the recorder's unsupported-band count by ten | The regional recorder comparison read 10. The runner now preserves the post-run diagnostic before deleting the generated files. |

These five faults were chosen for observability. The detection rate cannot
be extrapolated to arbitrary implementation errors. The two missing-frame
experiments above alter the inputs to the fixtures and are separate from
the five implementation changes.

### Extended mutation campaign

With `--extended`, the [mutation runner](../../tests/maritime/mutations.py)
repeats those five changes and adds nineteen more. The following sections
describe six timing and power changes, four DTN recovery changes and
four AIS reservation and reception changes. Four further changes target
sustained fleet load. The remaining change removes
distance from the optical extinction term. The optical fixture rejects
the resulting gain even though geometric spreading is unchanged.

All 12 unchanged fixtures passed in each build. Each of the 24
individual changes then failed with the expected diagnostic in both
debug and release. The diagnostic was absent from the corresponding
control log in every case.

## Timing and power boundaries

The gateway and VDE socket handle a deadline tie differently. The
[gateway](../../tests/module/MarineGatewayQueue_1.test) expires a record
before service at the same time. The [VDE socket test](../../tests/protocol/vdes/vde-ter-rac.md)
requires success when the ship decodes a matching acknowledgment at
the deadline of an already pending request. This is a local scheduling
rule. It does not establish a general expiry rule for all services.

The [AIS test](../../tests/protocol/ais/class-b-cs.md#when-the-first-candidate-is-busy)
uses the two nearest representable powers around each of three
thresholds. It checks the MAC decision against a decoded radio
transmission. The one-picosecond bursts exercise simulated interval
boundaries. They provide no evidence about physical receiver precision.

Each unchanged fixture passed in a private release build. Each change
below independently failed the indicated run.

| Deliberate change | First failure |
|---|---|
| Treat power equal to the threshold as busy | AIS run 2 rejected the busy indication at the lower limit. |
| Retain the minimum at the exact 60 s cutoff | AIS run 11 expected a clear first slot. |
| Start sensing one tick later | AIS run 14 missed the first tick of energy inside the window. |
| Reject a record one tick before expiry | Gateway run 5 admitted only one of two eligible records. |
| Expire queued records one nanosecond early | Gateway run 9 expired a record still valid when service opened. |
| Reject a matching ACK at the exact request deadline | VDE run 5 reported the wrong socket outcome. |

## Gateway recovery during a contact gap

[Five recovery runs](../../tests/protocol/maritime/marine-dtn-gateway.md#recovery-across-two-disconnected-contacts)
follow the same sensor's five readings through the gateway and both
shore applications. Runs 11 and 12 produce identical unique receipts.
In run 11 the buoy refuses reading 2 because its only bundle slot is
occupied. In run 12 the relay receives the same reading and the next
contact opens exactly at expiry. The test checks the admission result,
the original bytes at the relay and the absence of a stale transmission.

The unchanged release build passed in a private copy. Four independent
implementation changes each failed the corresponding comparison.

| Deliberate change | Observed failure |
|---|---|
| Give subsequent bundles a fresh 3.5 s budget | The first outgoing bundle after the gap had the wrong lifetime. |
| Omit the completion signal for a full store | The previous request still appeared pending at the next DTN handoff. |
| Allow another DTN request while admission is pending | The gateway chose DTN instead of UDP at 3.1 s. |
| Flip the final payload bit in subsequent requests | The first forwarded observation matched none of the source records. |

A separate edit changed the recorded UDP socket error count from 1 to 10
in run 14. The post-run comparison rejected the complete value.

## Local reservations and fleet entry

In the [two-ship test](../../tests/protocol/ais/fleet-contention.md),
changing a single low-power announcement moves only ship 1's first report.
Ship 0 still starts in slot 2252. The result changes from two decoded
reports to two rejected frames. When both ships instead hear all nine
reservations, neither transmits in the window. Counting shore deliveries
alone would miss the difference between collision and deferral.

Two independent changes in private release builds failed at 60 s.
Copying a decoded reservation from ship 0 into ship 1's slot table
changed ship 1's candidate set. Ignoring the same announcement on the
decoding ship changed ship 0's candidate set.

The [fleet probe](../../tests/protocol/ais/AisFleetContention.test)
compares actual radio starts with the shore receiver and reporting
module. These counts were observed in release. The test reconstructs
the expected frames for each run from the transmissions.

| Ships | Seed | Transmissions | Decoded | Rejected | Slots with a successful report on each channel |
|---:|---:|---:|---:|---:|---:|
| 1 | 0 | 8 | 8 | 0 | 0 |
| 80 | 1 | 638 | 370 | 268 | 7 |
| 80 | 2 | 637 | 374 | 263 | 7 |

An initial cutoff at 76 s counted the last three transmissions in
seed 2 before they reached shore. All three started in slot 2850 on
AIS 2. Ending at 76.0266 s kept the same departures and let the receiver
account for all three rejections. The counts describe this short entry
period under the threshold receiver model.

The unmodified fleet fixture passed in a private release build. Suppressing
the shore MAC's rejection signal failed the collision count in the first
80-ship run. In a separate build, allowing only ship 0's reports through
the shore reporting signal failed the frame comparison in the same run.
The single-ship control passed with each change.

## Sustained fleet load

The [integrated fleet test](../../tests/protocol/vdes/fleet-load.md)
compares sparse traffic with four minutes of overload on AIS, terrestrial
VDE or both. Each ship still sends six position reports per minute.
During joint overload the lowest four-minute delivery count for AIS
binary broadcasts is 69 out of 200 requests. Of those 200 requests,
80 went on air. The test checks each ship's local service result, radio
starts and shore deliveries separately.

The extra faults reduce the AIS allowance to 19 slots, permit a second
VDE transmission in one frame, suppress shore deliveries from ship 2
and deny that ship every fifth VDE frame while it has a backlog.
With that last change, ship 2 still delivers 15–17 messages per minute
in run 4. It passes the per-minute service checks and fails the comparison
between ships.

## Reception intervals at shore

The [field comparison](../../tests/maritime/ais-cadence.md) uses a separate
receiver archive from Piraeus. The median intervals matched the isolated
ship at 10, 6 and 2 seconds. The median ship's share of gaps longer than
1.5 times the nominal interval ranged from 24% to 35% across speed bands.
The archive records decoded messages only, so the missed transmission
counts in the fleet probe cannot be checked against it.

## Local verification

### Long simulations and displaced AIS renewals

The [resilience campaign](../../tests/resilience/README.md) passed in
debug and release on the working tree based on `8f5af204`. The two
builds also passed all 410 regular fixtures without skips. The regular
replay used the original 18 Class A entry runs. After adding seed 234,
the final 20-run fixture passed separately in both builds. The combined
index matches all 413 fixture files. The [inventory](../../doc/project/audit/fixtures.csv)
counts checks written directly in the regular fixtures. The 15 checks
moved into the [shared observer](../../tests/protocol/ais/ClassAReportingProbe.h)
still run in the hourly cases.

In a private release build, restoring the old renewal decision caused
the 24-hour test to fail at 7,561.333 s. The ship announced a voyage
report instead of renewing a displaced position. A search of stationary
one-hour runs with seeds 9 through 240 reproduced the failure with seed
234 at 3,240.187 s. Restoring the same decision failed exactly one of
the 20 regular entry runs.

Five separate changes to private release fixtures also failed their
expected checks. Stopping AIS two minutes early left the last reporting
window uncovered. Extending bulletin validity to 27 minutes kept the
shore broadcasting after the expected expiry. Doubling bundle capacity
removed the expected refusal. Moving the last relay replay past the stop
time reduced submissions from eight to seven. Delaying the last UDP
receiver restart lost a required delivery.

### Full replay with sustained fleet load

The complete suite passed in both builds with OMNeT++ 6.5.0 and INET
4.8.0. Each run log contained one named pass per selected fixture, with
no skips. All 410 file hashes matched the combined index. The ARDORA and
INET library hashes stayed unchanged throughout the replay.

| Selection | Debug | Release |
|---|---:|---:|
| Unit | 41/41 | 41/41 |
| Module | 86/86 | 86/86 |
| Protocol | 283/283 | 283/283 |
| Separate receiver references | 6/6 | 6/6 |

The first debug batch excluded the example network imported by
`VdesFleetLoad`. The [batch runner](../../tests/parallel-fixtures.py)
now keeps scenario packages available when a protocol fixture imports
one. Both full batches passed on replay. The eight fleet runs also
produced identical per-ship minute summaries in debug and release.

### Focused checks during development

All 80 AIS protocol fixtures passed in debug and release after adding
the nine local reservation and fleet runs. Each selected file had one
named pass per build and zero skips. The combined index matches all
409 native fixture hashes. This replay covered the AIS protocol suite.

The gateway follow-up passed all 19 maritime and 24 DTN protocol fixtures
plus four gateway and sink module fixtures in both builds, with zero
skips. The final relay receipt and pending-result checks passed again
in both builds. A release comparison of the ten existing gateway cases
found all 5,740 scalar entries unchanged.

The boundary checks on the working tree based on `5b39443e` passed
in debug and release. The selection covered all 43 VDES fixtures that
include the short-data probe directly or indirectly, six Class B CS
fixtures and both gateway queue fixtures. Each of the 51 fixtures had
a named pass and zero skips in each build. The release threshold test
also passed again after adding the decoded radio comparison. The index at that point matched all 407 fixture hashes.
The earlier 407-file replay below predates the boundary changes.

### Class A and sharing replay

The follow-up on `aea1abb2` passed all 407 native fixtures and six
receiver references in both modes. Debug ran in one batch. The release
runner received SIGTERM after 212 passes. The remaining 195 fixtures
passed in a second batch. The final logs match the indexed paths exactly
once per build with zero skips.

Substituting the original MAC in private builds failed the stronger entry check in
debug and release. For example, slot 22166 advertised 24424, five slots
beyond the upper limit of 24419.

Separate private release builds isolated the four decisions. Both
unchanged controls passed before the changes below.

| Deliberate scheduler change | Failure observed |
|---|---|
| Let Class A renew from the last actual slot without recentering | The announced target exceeded the selection interval. |
| Allow a static announcement to use the reserved position's communication state | The continuous schedule carried Message 3 where Message 1 was expected. |
| Skip reselection after a shore reservation displaces a slot | Slot 29634 advertised 31886, two slots beyond the allowed window. |
| Use the generic one-second retry when the window is exhausted | The original Message 8 control rejected the changed increment at 360.4 s. |

### Earlier replay

On 26 December 2026 the working tree based on `fe78e844` produced a
passing result for every indexed fixture in both builds. The path and
SHA-256 checks covered all 407 files. Each fixture had a named pass,
zero skips and a successful runner exit in the accepted run.

| Selection | Release | Debug |
|---|---:|---:|
| Unit | 41/41 | 41/41 |
| Module | 86/86 | 86/86 |
| Protocol | 280/280 | 280/280 |
| Separate receiver references | 6/6 | 6/6 |

Release passed in one complete run after the edits. Debug combines
the full selection with focused reruns. Editing `tests/run-test` while
it was executing caused five debug shell errors after simulation success.
Binary 8 ITDMA, Class B SO congestion, Class B CS sensing, Class A entry
and Class A static reporting all passed again with the runner held fixed.
The updated optical check also passed separately in debug. The earlier
supplemental DTN campaign was outside this replay.

The [workflow](../../.github/workflows/verification.yml) selects both
complete builds for model, scenario, test, build and CI changes because
several suites share radios and network definitions. An unavailable base
commit also triggers both builds. The [selection tests](../../tests/validation/test_native_selection.py)
ran locally. GitHub Actions execution and its elapsed time remain unverified.
