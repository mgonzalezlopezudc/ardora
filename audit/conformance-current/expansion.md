# Prioritized conformance test expansion

The [comparison ledger](expansion.csv) records a test and an observable
comparison for each of the 147 selections. The starting revision was
`ba0a7330`. The selection includes eight open P1 rows, 58 P2 rows, 78 P3
rows, V64, J09 and the timing part of J08. J08b records the separate
question of baseline symbol values.

The [current reassessment](v55-uncoordinated.md) covers 146 of 147
selected requirements. V55 remains partial. The [preceding review](seven-corrections.md)
closed A09, A47, V22, V24 and V64. The [previous
measurements](seven-partial.md) show the original timing, socket and
codec discrepancies.

The [reassessment of eight partial requirements](eight-partial.md)
closes V11 for the selected startup traffic. At that stage B20 and V55 were the
two partial P2 items. The isolated AIS sweep found 35 late departures
in 160 comparisons, and the Message 26 diagnostic found no socket
delivery after two successful radio arrivals.

The [seven-step review](seven-steps.md) closes V47 for the default and
custom pair A boards. At that stage three isolated seeds still failed
the separate A47 timing checks.

The [previous review](remaining9.md) revisits all nine partial requirements.
The V47 follow-up isolates a guard violation that blocked the first
bulletin. Both long-range delivery checks and their overlap controls
pass in each mode.

All 404 native fixtures passed again in both modes. The suite grew by 27
fixtures including the [follow-up](followup.md). The [24-item review](round24.md)
reassesses the previous 24 partial items. The A23 checks now pass.
The [timing review](review7.md) closes A02 and V48. The [previous
follow-up](remaining19.md) closes A06, A23, A56 and V07. The
[15-item review](remaining15.md) closes B05, B15, B23, V18, V42 and V62
within the selected profiles. Two finite
V18 reservation comparisons still fail in both modes. Each comparison here supplements
the prior evidence in the
[requirements ledger](requirements.csv). The table counts requirements,
so a single fixture may contribute to several rows.

| Selection | Reviewed | Covered within scope | Partial |
|---|---:|---:|---:|
| P1 | 8 | 8 | 0 |
| P2 | 58 | 57 | 1 |
| P3 | 78 | 78 | 0 |
| V64, J09, J08a | 3 | 3 | 0 |
| Total | 147 | 146 | 1 |

## What changed for P1

| ID | Discriminating observation |
|---|---|
| A20 | During a turn, an extra position report fits between the regular ones. The old reservation must still carry a report on the same frequency a minute later with its timeout decremented. |
| A24 | Reverse the two channels and compare actual two-slot transmissions against the opposite-channel guard. Separate runs check competing reuse priorities. |
| B13 | Delay transport connection by 1 or 1.5 seconds. Independently calculate Bundle Age and compare the bytes at TCP egress against observed ingress and egress times. The intermediate enqueue instant is inferred. |
| B14 | With creation time zero, move Bundle Age through lifetime and the local cap. Check the deletion reason, time and absence of later delivery. Already expired input is refused without a deletion report. |
| J14 | At each count from four through seven, force draws on opposite sides of one fifth and observe radio transmission. At eight identify the discarded packet. |
| V06 | Compare decoded fixed reservations at 221 and 223.5 km, suppression of actual mobile traffic and recovery after expiry. An addressed VDE reply in slot 438 defers ASM until slot 745. The unopposed control uses 438. A reserved bulletin slot also defers ASM. |
| V34 | Count requests at the receiver and repeats at the sender separately. Compare the three feedback masks with induced losses. An early abort in the two-loss case does not require the sender to spend the entire retry budget. |
| V54 | Observe pair C uplink fragments and acknowledgments with absent, active, renewed and expired terrestrial grants. A clear control must use the contested slot. On the exclusive band the same grant leaves all seven bursts in slots 4260–4266. Runs 11–14 check ship reception against active and expired upper-band assignments for terrestrial data and replies. |

## Additional profiles

[The JANUS note](janus.md) gives chip times, the opt-in chat configuration,
the independent vector and the limits of the receiver. J08a checks the
32-chip preamble and 144 data chips on the same transmission. J09 checks
the transition into separately coded cargo, the continuation of hopping,
the available reservation and the bytes delivered at the other end.

For V64 the [detector test](../../tests/unit/VdeSatBulletinDetector_1.test)
supplies complex chip samples to a separate detector. ITU-R M.2092-2
Annex 5 §2.5.2 supplies the two spreading codes. The test uses independently
packed vectors with overlapping start times, unequal amplitudes, phases
and frequency offsets. The controls include a single signal, silence,
truncation and the wrong frequency hypothesis. This establishes the
two-code case. Annex 6 §5 allows a wider set of systems depending on
modulation and coding. The [radio test](../../tests/protocol/vdes/M20922VdeSatTraining.test)
matches four distinct payloads in isolation. With all four overlapping,
the receiver reported two codes and delivered zero intact bulletins
in both the aligned and staggered cases. The four-preamble detector experiment
now includes a search across 25 carrier bins with exact and off-grid
signals. Rotating the only SS1 transmitter through four positions changes
the detected mask against an all-SS0 control. The synthetic scan now
checks every nonempty subset. It also recovers four simultaneous
signals with the same code and delay on four distinct carriers. Removing one radio at a time confirms
which source contributed SS1. Identifying four simultaneous sources
from a single radio observation remains open.

## Corrections exposed by the tests

* **AIS synchronization.** After a better source expires, eligible peers
  already heard can supply the replacement state and clock phase.
  The scheduler now treats reports exactly 40 seconds old as expired.
  The A02 comparison checks decoded state 2 one tick before expiry
  and state 3 exactly at expiry and at all tested later offsets.
* **AIS scheduling.** Preserve advertised positions across supplemental
  reports, avoid accumulated drift when changing cadence and keep static
  traffic clear of commitments. If the nearby renewal slots are all busy,
  search the remaining selection interval. Retry a blocked manufacturer
  report before starting the daily interval. The one-second retry delay
  is a simulator policy.
* **Bundle delivery.** A registered endpoint can temporarily lack a
  connected consumer. Defer ordinary and reassembled delivery until the
  endpoint is available again or retention expires.
* **Satellite acknowledgments.** After three consecutive missing replies,
  a successful fourth reply can omit the oldest data from its history.
  Apply the assumed-success rule to transmissions older than that history.
  Keep explicit retry requests and stop at the configured loss limit.

## How to reproduce a result

From the repository root, with the matching INET installation and
ARDORA libraries built, run the indexed path in both modes. For the
addressed-reply comparison use the following commands.

```sh
for mode in debug release; do
    MODE="$mode" .agents/skills/ardora-simulation/scripts/with-ardora \
        tests/run-test tests/protocol/vdes/M20922VdeTerShortAckWindow.test || exit 1
done
```

Check the named fixture, aggregate result and skipped count. The
[fixture inventory](../../doc/project/audit/fixtures.csv) counts candidate
failure checks in sources. Those counts alone do not identify which
branches ran.

## Review method

Independent reviewers inspected test-only snapshots for DTN and JANUS,
VDES, and AIS against the selected standards. The [follow-up](followup.md) lists the subsequent review and
final changes. Follow-up comparisons include complete TCP transfer IDs,
independent coding prefixes, separate ship and session changes,
unrequested fragment repeats, a final access opportunity, assigned slot
progression and the occupied span of a mobile transmission. Production
investigation was separate. The latest replay checks execution of the
revised tests. It cannot itself establish the accuracy of their expected
values.
