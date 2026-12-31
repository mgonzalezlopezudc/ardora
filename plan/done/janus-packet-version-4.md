# JANUS packet version 4 implementation and test migration

Revision 5 · Implemented locally · ARDORA base `c806779770563c046d825ff0beb40379a3010091` · Follow-up to [U1-C0P](../pending/u1-janus.md#u1-c0p--plan-compare-janus-editions-and-profiles)

**Implement packet version 4 only.** Every production JANUS transmitter originates version 4. Every receiver rejects all other versions before delivery, scheduling or forwarding. This is an ARDORA support policy. The annexes specify timing formulas for version 4 and above, but do not establish which future packet layouts ARDORA can decode. There is no version selector, fallback, compatibility mode or requirement to retain historical results.

Use [ANEP-87 Edition A Version 2](../../doc/project/evidence/protocol/janus/standards.md), Table I and Annexes B and C. The publication edition and the packet version are separate numbers. The [catalog](../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md), [acceptance checks](../../doc/project/evidence/protocol/janus/checks.md) and [fixture review](../../doc/project/evidence/model/janus/coverage.md) describe the starting point. Update them to this scope in J4-0.

The [execution record](../../doc/project/evidence/model/janus/results.md) covers the 17 fixtures and examples. During implementation, the private wake exchange also needed a new reservation. Index 73 now occupies 61.76 s and blocked the second sender in JanusInterruptedWake. Index 18 covers the required 3.3 s with 3.36 s of occupancy. The schedule diagram and packet trace use the measured example times.

## 1. Scope and public behavior

Cover 64-bit logical packets, CRC, Band A timing, ordinary access, peer occupancy, the existing opt-in single-repeat service and maritime gateway integration. Keep fixed background sensing as the default and the repeat service disabled by default. Cargo formats, physical wake tones, other bands, waveform modeling and INET changes remain outside this series.

Use a single supported version constant. Set it before computing the CRC. Raw field inspection may expose an unsupported four-bit value. Local transmission requests with such a value must fail without rewriting it or arming timers. At reception validate protocol, length, physical reception, CRC and version before interpreting any schedule. A rejected packet may still contribute acoustic energy. It must create no decoded occupancy, delivery or gateway output.

### SingleRepeat example

Use **Annex C index 2 (9 s)** for the opt-in sender and the [SingleRepeat example](../../examples/janus/omnetpp.ini). The demonstration compares an announced follow-up with the second regular departure at 7.2 s. The nearest available repeat to the original 10 s spacing is 9 s. The regular example keeps its 5 s generation interval. At 3 s the 2.2 s preparation window would overlap the sender's 1.1 s announcement. At 9 s there is time for an intervening transmission and a separate sensing window.

Keep the example at 30 s, run 0, with the buoy's application starting at 31 s. This isolates the exchange and exposes any unintended second repeat. Extending the run to 720 s would activate the buoy's periodic traffic. Use index 35 (720 s) only in reference checks and an isolated receiver test. The interval is simulated time. Measure wall-clock cost separately if needed.

## 2. Independent reference values

Use 160 chips/s and a 176-chip (1.1 s) baseline without wake tones. Use 1 ns ticks for the timing probes. Keep the gateway fixture at 1 ps to preserve its subnanosecond rejection test. For CRC-8 start at zero and process the first seven octets most significant bit first with feedback mask `0x07`.

| Control | Version 4 expectation |
|---|---|
| Unscheduled class 1, type 0, Tx/Rx set, application data `0x200000000` | `42 01 02 00 00 00 00 11` |
| Index 2 announcement, class 7, type 1, Tx/Rx set, low 26 bits equal to 42 | `46 07 06 08 00 00 2A 7B` |
| Matching follow-up with scheduling cleared | `42 07 04 00 00 00 2A 7A` |
| Reservation indices 0, 84, 85 and 127 | 0.32 s, 100.16 s, 105.28 s and 632.64 s |
| Repeat indices 0, 2, 35 and 127 | 3 s, 9 s, 720 s and 20,736,000 s |

All three packets clear mobility and forwarding. For the class 7 pair, set the schedule flag and the high application-data octet to 1 and `0x82` respectively on the announcement. Clear both on the follow-up. Zeroing that octet is a sender service convention. Unscheduled packets in general can use all 34 application-data bits.

For version 4 split the index into quotient and remainder (e, m) using divisor 16 for reservation and 32 for repeat. Compute reservations in integer milliseconds as `160 × ((m + 16) × 2^e − 14)` and repeats in integer seconds as `3 × (m + 1) × 60^e`. These expressions use mathematical exponentiation. Compare all values against independently extracted seconds, including index 10 in Annex C where the days column disagrees. Ignore the raised footnote 4 after Annex B index 127.

Check representability before conversion or addition. In J4-1 test the production deadline calculation directly with maximum simulation time M. For the sender, T0 = M − 10.1 s allows the follow-up to finish exactly at M. Moving T0 one tick later must fail even though departure still fits. For received occupancy, test the corresponding limits E = M − reservation duration and R = M − repeat interval − 1.1 s, then advance each by one tick. Leave no partial interval on failure. Use arithmetic tests for these extremes to avoid scheduling a simulation past M. Keep the separate native range case to verify local rejection before transmission or appointment creation.

## 3. Commit sequence

Each commit owns one deliverable. J4-0 prepares the independent expectations. J4-1 switches production behavior and retimes existing cases. J4-2 and J4-3 add discriminating tests only. J4-4 runs integration checks and records the results. The timing matrices below define J4-1 expectations even where a later commit adds a new probe.

### J4-0 · Establish the version 4 test basis

Trace packet construction, serialization, validation and schedule consumers during implementation. Include default-created headers, injected frames, receiver occupancy, sender appointments, the synthetic packet error rate (PER) receiver and the maritime gateway. Identify timer and packet owners.

Align the source record, catalog, features, checks, coverage and conformance decision with the version 4-only target. Remove the version 3 compatibility feature, Annex E acceptance checks and obsolete dependencies on prior results. Version 3 is useful only as an unsupported input. No comparison with the earlier toolkit or reconciliation of its digest is required.

Add a test-only reference generator under `tests/protocol/janus/` and compact version 4 expectations. Pin the 2024 PDF SHA-256 `dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549` for regeneration. Record the edition, Table I and Annexes B and C as the source. Keep draft expectations separate from the active fixtures until J4-1. Verify all 256 seconds values against the printed tables and derive all three wire vectors independently of the production serializer and CRC helper. Normal fixture runs must work without the PDF or local audit files.

### J4-1 · Switch the packet path and retime existing cases

Make one coordinated change to the header defaults, encoder, receiver, interval decoder, application, sender service and gateway. Remove superseded tables, old version checks and hard-coded appointment durations. Migrate existing fixtures and the example in this commit. No intermediate build should send a packet that its own receiver rejects or interpret version 4 with earlier timings.

Replace the toolkit-based JSON with the generated [reference vectors](../../tests/protocol/janus/JanusReference.h). Remove the superseded digest and update references in the fixture guides, [gateway design](../../doc/project/evidence/model/acoustic/janus-gateway-design.md) and [verification record](../../doc/project/evidence/model/janus/results.md). Mark unexecuted checks pending. Update the [example instructions](../../examples/janus/README.md), the [sender contract](../../doc/project/evidence/model/janus/scheduling-design.md), [fixture notes](../../tests/protocol/janus/scheduled-service.md), [showcase](../../showcases/janus/doc/scheduling.rst), guide, captions, diagrams and any recording depicting the old timing.

With the schedule flag set, the high eight application-data bits for the selected repeat are `0x82` (repeat bit plus index 2). Preserve the class, type and low 26 bits on the follow-up. Clear the schedule flag and high application-data octet and recompute the CRC. Update valid requests and malformed controls independently. A different valid repeat index is outside this sender service, but a receiver must still decode it. Check all 17 files in the selection below.

- In [JanusBaselineFormat_1](../../tests/unit/JanusBaselineFormat_1.test) and [JanusBaselineFormat](../../tests/protocol/janus/JanusBaselineFormat.test), verify encoding and decoding against independent bytes, packet filtering, printer output, field widths and CRC corruption. A field-width probe can represent 15 without granting it protocol support. Replace both 10 s schedule checks with 100.16 s for reservation 84 and 720 s for repeat 35.
- In [JanusIntervals_1](../../tests/unit/JanusIntervals_1.test), replace the aggregate digest with per-index comparisons for both modes. Report mode, index, expected duration and observed duration. Cover the schedule flag cleared, both endpoints, every exponent transition and preservation of the low 26 application bits.
- In [JanusNode_1](../../tests/module/JanusNode_1.test), check the actual emitted and delivered version. Exercise invalid application fields in [JanusNodeInvalidApplication_1](../../tests/module/JanusNodeInvalidApplication_1.test). Reject unsupported local requests before transmission.
- In [JanusIdleAccess](../../tests/protocol/janus/JanusIdleAccess.test), use a CRC-correct unsupported version 3 for case 27. Use an independent test peer to inject the prepared bytes into the receiving path. For any negative frame that the transmitting radio would reject locally, use a test-only raw frame source that preserves the channel and reception metadata. Never weaken the production transmit check. Require evidence that the intact frame reached the receiver before counting a rejection. Separately submit an unsupported local request and verify a local rejection with no transmission or timer.
- Add a radio transmission observer to JanusWakeExchange and JanusInterruptedWake. Check version and CRC on each emitted JANUS baseline, including the complete exchange after receiver recovery. Compare observed counts to each scenario’s scripted transmissions. Keep the application signal checks separate.
- Apply the following retiming to the existing fixtures. Use exact simulation ticks. Move all paired events, finish assertions, time limits and INI iteration lists together. When adding scenarios, update the fixture’s `%extraargs` run range and expected run statistics in the same commit. Recompute observation counts and contention outcomes from each stimulus. Prevent unintended periodic traffic by setting the next generation time beyond the run or using a single scripted request.

| Existing fixture or case | Version 4 stimulus and required observation |
|---|---|
| Idle access 2, 3 and 27 | A baseline ending at 2.2 s with reservation 84 occupies [2.2, 102.36) s when valid. Bad CRC and unsupported version must leave no decoded occupancy. Keep a positive reception control at the same power. |
| Idle access 6 and 7 | For arrival at 1 s, repeat 2 protects [10, 11.1) s. Queue at 7.3 s so the candidate starting at 9.5 s overlaps and is blocked. Require clear sensing before the case 6 decision. Replace case 7’s obsolete shorter-than-baseline scenario with the shortest valid repeat. Use index 0, protecting [4, 5.1) s. Queue at 2.2 s. The last sensing windows overlap the slot, so check busy observations, deferral and eventual release. With the schedule flag cleared at the same power, require departures at 9.5 s and 4.4 s respectively. |
| Idle access 13 | Index 60 gives 33.6 s from 4.05 to 37.65 s. The 100 ms window ending at 37.7 s overlaps the tail. The next one must be free of that reservation. With the original seed and first draw granting access, expect departure at 38.9 s. Extend the 6.6 s limit and prevent the next request at 33 s. |
| Idle access 14 | Index 84 reservations starting at 5 and 10 s end at 105.16 and 110.16 s. From the 12.9 s queue time expect 973 consecutive busy windows through 110.2 s, spanning the first expiry. The window ending at 110.3 s is clear. With the original seed require the first draw to grant departure at 111.4 s. Extend the limit past departure. |
| Idle access 34 | Repeat 2 received at 1 s must yield no second prediction at 19 s. Queue at 17 s so the eligible departure at 19.2 s occurs inside that hypothetical slot. |
| [Adaptive sensing](../../tests/protocol/janus/JanusAdaptiveAccess.test) | The index 84 reservation ending its baseline at 1.1 s expires at 101.26 s. Check occupancy across interruption and resumption, no early departure and eventual release. Extend the 14 s limit through the final observation and departure. |
| [PER reception](../../tests/protocol/janus/JanusPerReception.test) | Expect version 4 in successful delivery. Preserve the short delivery-versus-loss witness with index 84. Loss cannot install a reservation. The short run proves no expiry time. |
| [Scheduled service](../../tests/protocol/janus/JanusScheduledService.test) | Retain the 24 original scenario purposes. Count the additional J4-3 scenarios separately. Use the event times and outcome counts below. The 24 s ordinary limit suffices for the second nominal slot. Keep the range and early teardown cases separate. |
| [Maritime gateway](../../tests/protocol/maritime/MarineJanusGateway.test) | Keep the record prefix and use the class 1 vector for the final eight bytes. Change CRC `0x11` to `0x10` for the negative case. Verify full record, drop category, accepted, forwarded and delivered counts. |

### J4-2 · Add receiver boundary and injection controls

Use case 2 as the positive control for case 27. Change only version and CRC. Add a CRC-correct version 15 and separate short and overlong frames. Hold the protocol tag, power and reception metadata constant where applicable. Distinguish physical reception, energy sensing, invalid drops, decoded occupancy and application deliveries. Attribute direct MAC injections such as the missing-tag case only to MAC validation. For the gateway, verify that a CRC-correct unsupported version reaches the acoustic receiver and produces no forwarded record. Keep the existing unsupported-event case separate and verify that a subsequent valid frame still passes.

Use receiver-local timestamps. For a received baseline starting at R and ending at E, a reservation occupies `[E, E + duration)`. A repeat protects `[R + interval, R + interval + 1.1 s)`. Check overlap with the whole prospective transmission. Ending exactly at the start or starting at the end is eligible subject to sensing and guard rules.

Use two families of receiver scenarios. In each, a scripted announcement arrives at 1 s and ends at 2.1 s. Reservation 84 protects `[2.1, 102.26)` s. Repeat 35 protects only `[721, 722.1)` s. Keep received energy below the sensing threshold and confirm successful decoding in each positive case.

- **Interval boundaries.** For each stored interval `[S, F)`, test 1.1 s candidates ending at S and starting at F, shifting each candidate by ±1 ns as well. Compare the receiver's overlap decisions with the independent rule `candidateStart < F && candidateEnd > S`. Only the candidate ending after S and the one starting before F overlap in these two groups. For the reservation, candidates beginning before decoding are mathematical checks only.
- **Access decisions.** Use a fresh run for each single-shot request and a matched run without the announcement. Confirm the intended departure in the control. For simultaneous decoding use idle access case 2 separately. Queue at 0 s and receive from 1.1 to 2.2 s. Require decoding before the first access decision at 2.2 s and a departure at that instant in the schedule-cleared control (case 39). The 2.1 s expiry-test announcement ends too early for this decision. For the repeat, test prospective overlap with a clear sensing history. At expiry, check that occupancy has cleared even if the last 100 ms observation still overlaps the interval. Derive the first clear observation, guard eligibility and actual departure from the stimulus and contention draws. Record busy windows and departures separately.
- **Other controls.** Cover overlapping reservations, expired intervals, disabled scheduling and loss in separate cases. Allow at least 105 s for the 102.26 s expiry and 725 s for the 721 s repeat when probing release. Extend limits through observation, guard and backoff. Require the final probe to run before a case can pass.

Keep 22 initial observation windows. Only energy strictly more than 3 dB above background triggers the energy rule. Retain the modeled 176-chip Band A guard (a recommendation in §2.2.3) and existing contention rules. Check a free intervening slot, then prove a received repeat blocks an overlapping candidate even in the absence of an actual follow-up.

### J4-3 · Add independent sender and peer witnesses

The sender uses its confirmed announcement transmission start T0. Enqueue time is irrelevant. Copy the interval, identity and required observation fields before ownership transfer. The FIFO owns queued packets until the MAC pulls them. Arm preparation and deadline once. Keep local appointments separate from received occupancy. At the deadline process ordinary-priority arrivals and the final observation before deciding.

Use the following times for the clear-channel control. Compare both transmitted packets byte for byte with the class 7 vectors in section 2. Also inject those literal bytes into the decoder and check the fields independently.

| Observable | Time for index 2 |
|---|---:|
| Announcement starts | 2.2 s |
| Preparation starts, 22 windows before deadline | 9.0 s |
| Follow-up starts | 11.2 s |
| Peer arrival at 150 m and 1,500 m/s | 11.3 s |
| Peer reception ends | 12.4 s |
| Next nominal sender and peer starts, neither scheduled | 20.2 s and 20.3 s |
| End of the hypothetical second peer slot | 21.4 s |

Add a delayed-start run with the same announcement enqueue at 0 s. In both this run and case 0, queue the follow-up at 4 s. Select and verify a reproducible initial delay that puts T0 strictly between 2.2 and 4 s. Drive above-threshold energy during initial sensing, then leave the channel clear. Measure T0 at the radio and use it to calculate the expected deadline independently of the fixture’s fixed due time. Replace the fixed first peer arrival assertion in this run with T0 + 0.1 s. Check that the 22 dedicated windows span `[T0 + 6.8 s, T0 + 9 s)`, the follow-up departs at `T0 + 9 s` and the peer receives it from `T0 + 9.1 s` to `T0 + 10.2 s`. Require no follow-up or terminal outcome at 11.2 s. Extend monitoring through `T0 + 19.2 s` for this run.

Retain the original scenario numbers. Apply these times in J4-1. Let D = 11.2 s and use sender-local reception times for interference. Check each outcome time, packet identity and drop count, including no late retry.

| Scheduled service cases | Stimulus and distinguishing observation |
|---|---|
| 0, 1, 2, 9, 22 | Supply the matching follow-up at 4 s, D, D + 1 ns or D − 1 ns in cases 0, 1, 2 and 22 respectively. Only the late packet misses. In case 9 supply the wrong ID at D and reuse the announcement ID at 14 s. Expect one missing outcome and two drops. |
| 3, 12–14 | Omit the follow-up. For case 3 use the second-slot probe below. Queue at 8, 9.1 and 10.2 s respectively in cases 12–14. The first departure at 10.2 s ends exactly at 11.3 s. The other attempts encounter the prediction, with a busy window ending at 12.4 s and a clear one at 12.5 s. Require eventual departure. |
| 4, 17–19 | End interference at D for final-window excess (4) and a decoded below-threshold reservation (19). Verify the latter blocks despite clear energy. For guard cases 17 and 18 end the 10⁹ pW interference at 10.1 s and 10.1 s + 1 ns. Ensure the tiny overlap makes the next 100 ms window busy only in case 18. Check last busy ends of 10.1 and 10.2 s and success only at guard equality. |
| 5–8 | Queue a head emergency at 10 s or D. Check cancellation at that instant. In case 5 drop the stale follow-up queued at 11 s. Queue an emergency at D + 1 ns or behind the held follow-up at 5 s in cases 7 and 8. Both must wait until 12.3 s. |
| 10, 11 | Start ordinary sensing at 5.7 s for TX from 7.9 to 9 s. Queue a second ordinary packet at 8 s only in case 11. Queue the follow-up at 8.1 s in both. Case 10 succeeds. In case 11 the second ordinary packet takes access at 9 s, the appointment expires then and the ordinary packet departs at D. Verify the payload since both scenarios have identical departure times. |
| 15, 16, 20 | Case 15 rejects bad CRC, reservation, wrong repeat index, foreign protocol and orphan follow-up requests, then sends one ordinary control. Use index 3 for the wrong repeat. Cases 16 and 20 exercise disabled service and range rejection respectively. Use a valid version 4 announcement for cases 16 and 20. Verify the disabled service sends the tagged announcement through ordinary access with its schedule flag intact. |
| 21, 23 | Stop case 21 at 10 s. In case 23 interrupt RX at 10 s and resume at 10.2 s. Require unavailability at interruption and a stale follow-up drop after resumption. |

| Scenario class | Expected repeat outcome count |
|---|---|
| Eligible follow-up or eligible head-of-line emergency | One, sent or canceled by emergency respectively. Distinguish a queued emergency behind the follow-up. |
| Missing, late or wrong ID, busy channel, guard violation, unavailable receiver | One terminal failure of the appropriate kind per accepted appointment. Check its time and any packet drops separately. |
| Invalid request, range rejection, service disabled | Zero. No appointment was armed. Check the expected ordinary traffic and rejected request counts separately. |
| Teardown with a pending appointment | Zero before shutdown. Verify cancellation of outstanding timers and absence of post-destruction callbacks. |

Keep the early shutdown case. Add a separate live teardown run with an observer outside the sender. Give the interferer its own stationary position so its antenna no longer depends on the deleted sender’s mobility module. Confirm preparation has started and the deadline is pending, then delete the sender at 10 s. Check that its observation and deadline events leave the future event set. Keep the observer running past 11.2 s and require a final checkpoint, no stale callbacks, no repeat outcome or follow-up, and no leaked objects at shutdown.

In the clear-channel success run, count exactly one announcement and one matching follow-up. Monitor departures through 21.4 s and require no second follow-up. Use case 13 to prove the first predicted slot blocks an overlapping candidate without a follow-up. In case 3, queue the peer at 18.1 s for a 20.3 s departure. Require no renewed occupancy and actual departure inside the hypothetical second slot. Verify each final probe ran. A longer simulation limit alone proves neither condition.

### J4-4 · Verify integration and record current evidence

- Exercise JanusAcousticNoiseObservation_1, JanusMacDestruction_1, JanusBackgroundEstimation_1, JanusContentionProbability_1 and JanusImportedChannel. Verify the attempt drops when the contention count reaches 8 and the next attempt starts at 1. Verify pending appointment cleanup with the J4-3 live teardown run. The ordinary shutdown fixture covers a pending packet and observation timer.
- Exercise JanusWakeExchange and JanusInterruptedWake as private exchange tests. Verify version 4 packet fields separately from their application behavior. These checks cannot establish on-air wake tones or contiguous cargo.
- Run PointToPoint, AdaptiveBackground and SingleRepeat with the documented inputs. Compare the second PointToPoint departure at 7.2 s with the SingleRepeat follow-up at 11.2 s. Require exactly two SingleRepeat departures and two successful peer deliveries in 30 s. Check that regular periodic traffic continues in the other configurations and the buoy stays silent in all three. Record current outcomes and limitations in the ledger and release notes.

## 4. Verification and completion

Start a fresh Bash script in the ARDORA root. Follow the [build instructions](../../README.md) for both modes first. Set `OMNETPP_ROOT` and `INET_ROOT` to absolute paths if they differ from the defaults. The native runner activates ARDORA. The following selection covers the 17 existing fixtures. Add any new files to the recorded selection. Run each mode with its matching libraries. Capture logs outside the runner's temporary directories.

```bash
set -eo pipefail
root=$PWD
omnet=${OMNETPP_ROOT:-"$HOME/omnetpp"}
inet=${INET_ROOT:-"$root/../inet"}
unset INET_ROOT
cd "$omnet"
source ./setenv -q
cd "$inet"
source ./setenv -q
export INET_ROOT="$PWD"
cd "$root"
set -u
logs=$(mktemp -d)
printf 'Logs in %s\n' "$logs"
cases=(tests/unit/Janus*.test tests/module/Janus*.test
       tests/protocol/janus/*.test tests/protocol/maritime/MarineJanusGateway.test)
failed=0
for mode in debug release; do
    for fixture in "${cases[@]}"; do
        if ! MODE="$mode" tests/run-test "$fixture" 2>&1 |
            tee "$logs/$mode-${fixture##*/}.log"; then
            printf '%s %s\n' "$mode" "$fixture" >> "$logs/failures"
            failed=1
        fi
    done
done
for target in check-project check-models check-manual; do
    if ! make "$target" 2>&1 | tee "$logs/$target.log"; then
        printf '%s\n' "$target" >> "$logs/failures"
        failed=1
    fi
done
exit "$failed"
```

Run the block in a Bash script. It records failing fixtures and continues through both modes. A failed fixture can leave individual scenarios unexecuted. Count files, executed scenarios and assertion coverage separately. Verify selected run IDs and finish counts. For checks used as release evidence, use explicit comparisons that remain active in release builds and keep side effects outside assertions. A success message alone is insufficient.

For each [ledger row](../../doc/project/evidence/model/janus/coverage.md), record the version 4 case, stimulus, expected and observed result, build, revision, run identity and log location. Require positive and negative receiver paths, no silent fallback, the full interval comparison, boundary and gateway checks, and unaffected sensing controls before claiming version 4 support. Keep the reference generator and its checked-in expectations consistent by regenerating from the pinned PDF and comparing files before sign-off. Report remaining waveform, cargo and interoperability gaps. The linked execution record owns observed results.
