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
Two restart probes check MAC timers, queued work and radio commitments.
A gateway restart fixture compares volatile and persistent bundle storage.
A capacity fixture follows repeated queue overflow and bundle refusal.
A fallback fixture follows replicated readings across two failed paths.
Four seeded sequences test feedback after joint outages.
The [refresh table](fixture-refresh.csv) records the 53 paths reviewed
through the joint outage study, their selections and the limits of the
evidence. At that stage, the other 365 fixture files still matched the
earlier index. The [local verification](#local-verification) below
distinguishes subsequent regression runs from that review.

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
repeats those five changes and adds 34 more. The following sections
describe six timing and power changes, eight DTN recovery changes and
four AIS reservation and reception changes. Four further changes target
sustained fleet load. Five exercise MAC cleanup during restart, three
affect bearer selection and duplicate handling, and three change how
the gateway learns from receipts. The remaining
change removes distance from the optical extinction term. The optical fixture rejects
the resulting gain even though geometric spreading is unchanged.

On 26 December 2026, all 18 unmodified controls passed in each build.
Each of the 39 faults produced its expected diagnostic in both debug and
release. None of those diagnostics appeared in the corresponding controls.
For example, suppressing the full-store result left a request pending at
the next handoff at 5.6 s in both builds.

The DTN gateway now reports acceptance and refusal at the same call site.
The refusal mutation suppresses only the full-store outcome there.
`make check-project` checks that every mutation still has a unique source
match and a control fixture. Detecting the fault requires running the
mutated model.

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

### Full replay after the gateway and restart additions

On 26 December 2026, all 426 fixtures passed in both builds. The isolated
snapshot matched the model and fixture files at `3cc4033f` with the local
test additions. All 418 paths from the earlier review remained present.
Of those, 148 still matched their recorded hashes and 270 had changed.
Eight additional paths brought the total to 426. This replay checks
regressions. The earlier requirement assessments retain their original scope.

| Selection | Release | Debug |
|---|---:|---:|
| Unit | 43/43 | 43/43 |
| Module | 88/88 | 88/88 |
| Protocol | 292/292 | 292/292 |
| Long simulations | 3/3 | 3/3 |

The first release batch received SIGTERM before recording a protocol
result. The entire protocol selection ran again with two workers. For
each build the accepted logs contain one named pass per path, successful
exits and zero skips.

Two later additions, `LtpSegment_1` and `M20922VdeTerWarningSession`,
passed in both builds on a separate snapshot through `978fb963`. All 426
earlier fixture files retained their hashes. Only the two additions ran
against the newer LTP implementation.

### Joint outages and delayed receipts

The [outage test](../../tests/protocol/maritime/marine-unified-gateway.md#learning-from-receipts-after-joint-outages)
produced the same totals for seeds 7, 13, 31 and 61. Of 28 readings,
eight expired in the queue, one expired in the bundle store and 19
reached shore. The gateway credited 13 timely receipts and ignored
four late ones. Shore could not send the other two. Checking only totals
would miss which readings expired and which bearer carried each survivor.

The unmodified control passed and all three faults below failed in
private debug and release builds. Each build reused the local object
cache and recompiled the gateway for each change.

| Injected fault | First difference in seed 7 |
|---|---|
| Treat a timeout as success | Reading 4 stayed on UDP at 76 s instead of moving to DTN. |
| Credit an old receipt to an active attempt | Reading 5 moved to DTN at 80.25 s instead of returning to UDP. |
| Increase the feedback weight from 0.75 to 0.84375 | The handoffs matched, but the final UDP probability rose from 0.809524 to 0.867659. |

A separate release run shortened the first return delay by 200 ms.
The receipt still missed its deadline. The UDP input vector exposed
its arrival at 75.90 s instead of 76.10 s, before the next DTN attempt.

The outage and fallback tests passed in both modes, as did the unified
gateway, DTN forwarding and two adaptive selection fixtures. The isolated
index based on `85d800ee` with these additions matched 415 regular files
and three long simulations. This was a targeted replay.

### Replicated observations during two delivery failures

The [fallback test](../../tests/protocol/maritime/marine-unified-gateway.md#two-failed-paths-and-a-later-bundle-contact)
checks the gateway decision separately from the outcome at shore.
In run 2, the terrestrial service completed successfully while the
direct sender recorded two socket errors and the terrestrial bridge
recorded one. Reading 0 never reached shore. Reading 1 arrived through
the bundle contact at 68 s. Its second transmission at 69 s produced
one duplicate at the destination agent and no second sink delivery.

At the second handoff of reading 1, adding a picosecond to the predicted
DTN delay placed arrival exactly at expiry and changed the selection
to UDP. With the earlier prediction, moving the actual contact from
76 s to 75.999 s restored delivery at 75.99901205 s. The two comparisons
exercise different decisions with the same original deadline.

Five independent changes to the recorded release results failed the
post-run comparison. They altered an admitted payload, added a missing
UDP receipt, duplicated a DTN receipt, removed the last timely DTN
receipt and changed the bridge socket error count from 1 to 10.

Private debug and release builds each detected three implementation
faults. Keeping the original bearer for the second copy changed run 0's
handoffs. Accepting a predicted arrival at expiry changed run 3's last
handoff to DTN. Treating an identical replay as new raised run 0's UDP
sink count from two unique readings to three.

The fallback, unified gateway, multi-bearer gateway, DTN forwarding
and two adaptive selection fixtures passed in debug and release.
The fallback fixture also passed with the showcase configuration from
`85d800ee` and the local libraries. An isolated inventory with the
lifecycle, capacity and fallback changes matched 414 regular fixtures
and three long simulations. Only the six selected fixtures ran here.

### Reusing capacity after overload

The [capacity fixture](../../tests/protocol/maritime/marine-dtn-gateway.md#reusing-queue-and-store-capacity)
checks five consecutive overload cycles in each of five runs. Reducing
the gateway queue by one byte changes five delivered identities without
changing the total. Removing one byte from the two-bundle store reduces
unique receipts from 20 to 10.

A separate release check opened individual service windows for the
first four offers. The control admitted observation 7 at 9 s. Moving
only that offer one nanosecond earlier failed the expected admission
result. Requiring a full-store refusal for 7 and delivery of 8 instead
passed, with the same total at shore.

Both private builds detected the two new faults and the two restart
faults below. Each new fault left one byte charged after space should
have been released. In the 102-byte queue run, the second cycle
lost its third admission. The next accepted reading exposed the sequence
mismatch just after 20 s. In the 190-byte store run, the first expiry
left only 94 bytes available. The response at 9.1 s showed that the
agent had refused observation 7.

The queue, bundle store, forwarding, restart, capacity and long DTN
recovery fixtures passed in debug and release. A separate inventory
check on `85d800ee` with the lifecycle and capacity tests matched all
416 indexed hashes. That selection contains 413 regular fixtures and
three long simulations. The six-fixture run did not replay the full set.

### Gateway crashes during bundle admission

The [gateway restart test](../../tests/protocol/maritime/marine-dtn-gateway.md#repeated-crashes-with-an-admission-result-in-flight)
interrupts four admissions after the agent has accepted each bundle.
The gateway records four unknown outcomes in both runs. Shore receives
four fresh observations with volatile storage and six observations with
persistent storage. Of the four interrupted bundles, the persistent
agent recovers three. Two reach shore and one expires at the next
contact. The fourth expires while the agent is down.

Six fixtures passed in debug and release on the working tree based on
`dc794ecf`. They cover gateway restart, DTN forwarding, multi-bearer
and unified gateway operation, scheduled routing and the long DTN
recovery scenario. The reviewed index contains 412 regular fixtures
and three long simulations. All 415 file hashes matched the index.
Only the six selected fixtures ran in this check.

The unchanged restart test passed in both private builds. Each build
also detected both new faults. Clearing a newer pending request on a
stale reply left the monitor waiting for a completion at the next
handoff. Discarding the persistent store at the first crash caused
the first submission to miss its expected contact.

Two separate release runs moved one restart by one nanosecond.
Restarting at 45 s instead of one tick earlier reduced the recovered
count from three to two. Restarting one tick before 105 s increased
it to four. The scalar comparison rejected both changes.

### MAC cleanup after shutdown and crash

Seven lifecycle fixtures passed in each build on the working tree based
on `dc794ecf`. They cover AIS station restart, Message 8 lifecycle and
restart, ASM queue cleanup, shared AIS and ASM equipment restart, and
two terrestrial VDE session restart fixtures. This step brought the regular selection to
411 fixtures and the combined index to 414, including the three long simulations.

The [AIS probe](../../tests/protocol/ais/M13716AisBinary8Restart.test)
checks a pending access attempt. The [VDE probe](../../tests/protocol/vdes/VdeTerRepeatedRestart.test)
interrupts eight active transfers across two runs, each with a queued
successor. Both probes inspect the simulator's future event set before
interruption and one tick after shutdown or crash. A stale timer can
therefore fail a run even if a later restart would cancel it.

Both controls passed and all five new faults failed with their expected
diagnostics in private debug and release builds. Only the five MAC changes were included in this replay.

| Injected fault | Observed failure |
|---|---|
| Leave the AIS access timer scheduled | The access timer remained after stop. |
| Leave the VDE data timer scheduled | The next fragment timer remained after stop. |
| Send graceful interruption notifications on crash | The application received an unexpected callback. |
| Omit the queued request's shutdown result | A pending request remained after graceful shutdown. |
| Retain the queue during shutdown | The restarted vessel requested access before the next submission. |

### Long simulations and displaced AIS renewals

The [resilience campaign](../../tests/resilience/README.md) passed in
debug and release on the working tree based on `8f5af204`. The two
builds also passed all 410 regular fixtures without skips. The regular
replay used the original 18 Class A entry runs. After adding seed 234,
the final 20-run fixture passed separately in both builds. At `dc794ecf`
the combined index matched all 413 fixture files. The [inventory](../../doc/project/audit/fixtures.csv)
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
