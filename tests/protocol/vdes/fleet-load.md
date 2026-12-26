# Can each ship still reach shore under sustained load?

Three ships each offer 200 AIS binary broadcasts and 200 terrestrial VDE
messages during four minutes of joint overload. In seed set 0 each ship
transmits 80 AIS broadcasts. Shore receives 75 from ship 1 and 69 from
ship 2. Counting only departures
would hide that difference.

The [fleet test](VdesFleetLoad.test) uses the production Class A and
terrestrial VDE services on the same vessel. Each ship has a single
transmitter shared between the two services. The test drives the sockets,
observes radio transmissions and compares them with the shore applications.

## Workload

The eight runs use the same three stationary ships and two seed sets.
Load bit 0 selects AIS Message 8. Bit 1 selects unacknowledged VDE
short data, Message 93. The load applies to each ship.

| Interval (s) | Selected service | Other service |
| --- | --- | --- |
| 0–120 | Allow channel entry and bulletin acquisition | Same |
| 120–180 | Three requests per minute | Same |
| 180–420 | Fifty requests per minute | Three requests per minute |
| 420–540 | Three requests per minute | Same |

Sparse requests start 3, 6 and 9 seconds into the minute for ships 0, 1
and 2 respectively. Each ship repeats twice at 15-second intervals.
Under overload every ship submits once per second from second 3 through
second 52. This exceeds both the Class A allowance of 20 one-slot
broadcasts per minute and the configured VDE allowance of one burst per
90-slot frame, or 25 per minute. The four-second request windows close
before the next minute. No application request carries into the next
phase. The simulation ends at 541 seconds.

The shore advertises an 18-hexslot random access search interval
(108 slots or 2.88 seconds). The default 235 slots span more than the
four-second request lifetime. The bulletin remains valid for 15 minutes.
In a pilot with the five-minute default, shore deliveries stopped at
300 seconds even in the sparse control. The longer lifetime keeps that
change of access conditions outside the test.

## What reached shore

Each entry gives transmissions and shore deliveries during the four
high-load minutes, in ship order 0, 1, 2. The shore received every sparse AIS request. For sparse VDE,
ship 2 in runs 0 and 3 and ship 1 in run 1 delivered 11 of their 12
requests in that interval. The other ships delivered all 12.

| Run | Seed | High load | Transmissions per ship | Deliveries per ship |
| ---: | ---: | --- | --- | --- |
| 2 | 0 | AIS only | 80, 80, 80 | 74, 73, 73 |
| 3 | 1 | AIS only | 80, 80, 80 | 76, 72, 72 |
| 4 | 0 | VDE only | 76, 82, 73 | 73, 79, 69 |
| 5 | 1 | VDE only | 84, 81, 79 | 84, 81, 79 |
| 6 | 0 | Joint, AIS | 80, 80, 80 | 72, 75, 69 |
| 6 | 0 | Joint, VDE | 81, 78, 77 | 79, 77, 75 |
| 7 | 1 | Joint, AIS | 80, 80, 80 | 72, 75, 73 |
| 7 | 1 | Joint, VDE | 71, 75, 74 | 70, 74, 74 |

Shore received all six Class A positions from every ship in every
measured minute. The shared transmitter excludes slots committed to AIS
random access when selecting a VDE transmission opportunity. Six sparse
VDE requests expired four seconds after submission.

| Run | Ship | Submission time (s) |
| ---: | ---: | ---: |
| 0 | 2 | 369 |
| 1 | 1 | 381 |
| 2 | 0 | 513 |
| 3 | 0 | 483 |
| 3 | 2 | 309 |
| 7 | 2 | 429 |

## Checks and limits

Each payload carries the ship index and submission second. The test
matches every request ID to one completion, then compares local success
with an actual radio departure for that payload. It checks VDE expiry
at the deadline and AIS refusal on allowance exhaustion. It also checks
the slot boundaries, the absence of overlapping local transmissions and
the separation between consecutive Class A position reports.

All three paths to shore are 1,200 metres long. Co-channel bursts in the
same slot therefore arrive together with equal power. The test reconstructs
which slots shore can decode from the transmitted frequencies, occupied
slots and shore's own transmissions. It checks individual deliveries,
including position reports, against that reconstruction. In an earlier
layout the middle ship was closer to shore and delivered 11 VDE packets
that the equal-delay rule would have classified as lost. Applying that
rule to unequal paths would be incorrect.

The following regression bounds were chosen for these fixed workloads
after inspecting the pilot runs. They are local test criteria, with no
claim of a standard requirement or a general guarantee of fair access.

- Every loaded ship sends 20 AIS broadcasts or 13–25 VDE messages per
  minute and delivers at least 75% of those departures.
- Across four minutes, the ship with the fewest deliveries must reach
  at least 80% of the best ship's count for that service. The lowest
  observed ratio was 69/79 in run 4.
- Every ship delivers at least five of its six position reports per
  measured minute.

The minute checks detect prolonged service loss. The four-minute ratio
also detects persistent unequal service. For example, denying ship 2
every fifth VDE frame while it had a backlog still allowed 15–17
deliveries per minute in run 4. The ratio check caught the disadvantage.
Two seeds and three ships cannot establish long-term starvation freedom
or capacity for a larger fleet.

## Replay

From the repository root with both builds available, run

```sh
source ./setenv
MODE=release tests/run-test tests/protocol/vdes/VdesFleetLoad.test
MODE=debug tests/run-test tests/protocol/vdes/VdesFleetLoad.test
```

The [extended mutation campaign](../../maritime/README.md#check-whether-a-defect-is-detected)
checks the reduced AIS allowance, excess VDE access, suppressed shore
delivery and unequal access under backlog in private builds.
