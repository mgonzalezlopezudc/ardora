# DTN observation forwarding

The optional gateway retains the inherited observation FIFO and pace.
The DTN service submits a complete v1 observation record as a bundle
application data unit through a zero-delay local request gate. The gateway
retains request metadata until it receives the BPA's typed admission result.
The source ID, observation sequence, creation time and payload bytes survive
both convergence-layer hops. The BPA assigns its own bundle identity.
[Selector](../../../src/ardora/applications/maritimedtnvde/MarineDtnMultiBearerGateway.cc)
[Bundle forwarding profile](../dtn/bundle-contacts.md)
[Wire subset](../dtn/bundle-format.md)

The final observation adapter reconstructs the original exclusive deadline
from the observation's creation time and the same configured maximum record
age. The adapter rejects stale arrivals before the ordinary sink's duplicate
and freshness accounting. The destination boundary is exercised independently
of bundle expiry in the module fixture.
[Destination adapter](../../../src/ardora/applications/maritimedtn/MarineDtnObservationSink.cc)
[Destination boundary test](../../module/MarineDtnObservationSink_1.test)

## Contact and deadline checks

The test generates the observation at 1 s. The gateway offers it at 2.1 s
with an observation deadline of 4.5 s. The shared BP epoch offset is
1000 ms, so the bundle creation timestamp is 3100 ms and its lifetime
is 2399 ms. The wired UDP convergence layer submits at 2.2 s on the
first contact and 3.1 s on the second. A later relay contact at 3.4 s
sends the same 95 B bundle again. The receiving BPA counts the duplicate
and the observation sink receives one unique record. The monitor compares
the relay and receiver bytes with the original submitted bundle.

The fractional-deadline control offers the record at 2.099999999 s with
an observation deadline of 4.5005 s. The bundle creation timestamp is
3099 ms and the lifetime is 2400 ms. Its first expired simulation tick
is 4.5 s, the opening of the second contact. The relay therefore submits
no copy. In the same-millisecond control, both the opportunity at 2.1001 s
and the deadline at 2.1009 s lie in a partially valid bucket. The record
stays queued until expiry.

## Accounting and lifecycle checks

| Case | Handoffs | Admitted | Rejected | Unknown | First / second CLA submissions | Unique DTN / UDP receipts |
|---|---:|---:|---:|---:|---:|---:|
| Two contacts and repeat | 1 | 1 | 0 | 0 | 1 / 2 | 1 / 0 |
| Fractional deadline | 1 | 1 | 0 | 0 | 1 / 0 | 0 / 0 |
| No contact | 1 | 1 | 0 | 0 | 0 / 0 | 0 / 0 |
| BPA capacity refusal | 1 | 0 | 1 | 0 | 0 / 0 | 0 / 0 |
| Delayed admission result | 1 | 1 | 0 | 0 | 1 / 1 | 1 / 1 |
| Same-millisecond deadline | 0 | 0 | 0 | 0 | 0 / 0 | 0 / 0 |
| Graceful stop with pending result | 1 | 1 | 0 | 0 | 1 / 1 | 1 / 0 |
| Application crash with pending result | 1 | 0 | 0 | 1 | 1 / 1 | 1 / 0 |

With a delayed admission response, UDP can submit the next queued
record at 3.1 s while the first record's result remains pending until
3.6 s. The application stop drains the pending result before completing.
In the crash case the independent BPA still owns the admitted bundle and
the gateway counts an unknown disposition once. The late result increases
only the stale-result count. These controls cover application lifecycle
while the local BPA remains up.

## Recovery across two disconnected contacts

In [runs 10–14](MarineDtnGateway.test), the absence of reading 2 at
shore has two distinct explanations. With one bundle slot, the buoy
refuses the reading. With two slots and a late onward contact, the relay
receives the reading but cannot forward it before expiry. The test
distinguishes these outcomes by following the bytes at each hop.

Source 42 generates five readings one second apart. Each has a 3.5 s
age limit. The gateway waits at least one second between handoffs.
Both UDP and delay-tolerant networking (DTN) are available at 2.1 s.
The adaptive selector uses equal delay estimates of 1 s and prefers DTN
by its higher estimated delivery probability (0.95 versus 0.90).
These estimates are fixture inputs. The first actual bundle contact
opens at 5.9 s.

| Sequence | Sample | Gateway decision | Expected outcome |
|---|---:|---|---|
| 0 | 1 s | DTN at 2.1 s | Admission succeeds. The bundle occupies a slot until 4.5 s and expires before contact. |
| 1 | 2 s | UDP at 3.1 s | The first DTN result is pending until 3.6 s. The wired sink receives the reading unless its port is unbound. |
| 2 | 3 s | DTN at 4.1 s | The buoy needs a second slot. Its admission result arrives at 5.6 s. An admitted copy expires at 6.5 s. |
| 3 | 4 s | DTN at 5.6 s | The result for reading 2 frees the gateway to submit again. Reading 3 reaches shore before the local admission result returns at 7.1 s. |
| 4 | 5 s | No further service | The DTN window closes at 6 s. The reading expires in the gateway queue at 8.5 s. |

The two contacts use the UDP convergence layer to move bundles via
the relay. The separate wired UDP path bypasses the relay entirely.

| Run | Buoy bundle slots | First relay opportunity | Unique DTN sequences | Wired UDP sequences |
|---|---:|---:|---|---|
| 10 | 2 | 6.2 s | 2, 3 | 1 |
| 11 | 1 | 6.2 s | 3 | 1 |
| 12 | 2 | 6.5 s | 3 | 1 |
| 13 | 1 | 6.5 s | 3 | 1 |
| 14 | 1 | 6.5 s | 3 | None |

At 6.8 s the relay sends reading 3 again. The shore bundle agent must
count one duplicate and deliver a single copy to the application. Run 14
moves the wired sink from port 3000 to 3001. The gateway still records
one UDP submission and receives one socket error. The test checks that
the queue, all three bundle stores and the pending admission are empty
at 9 s. The scenarios model scheduled contact gaps and an unbound port.
They do not exercise a node restart or a broken connection mid-transfer.

## Repeated crashes with an admission result in flight

An unknown admission can still reach shore. In the
[restart fixture](MarineDtnGatewayRestart.test), the bundle protocol
agent accepts observation 0 at 8 s. The result takes ten seconds to
reach the gateway application. Both modules crash at 9 s. The test
checks the scheduled result's identity, creation time, acceptance and
arrival time when the gateway marks the request unknown.

The gateway application and the agent restart at 10 s. Persistent storage
retains observation 0 for contacts at 11 and 12 s. Volatile storage loses
it. At 17 s the gateway submits observation 1. The old result arrives at
18 s while that new request is pending. Only observation 1's own result
at 27 s can complete it.

The vessel's terrestrial VDE MAC stays up to confirm socket closure.
The UDP convergence layer and the shore receiver also stay up. The test
models application and agent crashes within one simulation. It does
not exercise a power cycle of the entire node or disk persistence.

| Interrupted sequence | Crash | Restart | Expected outcome with persistence |
|---|---:|---:|---|
| 0 | 9 s | 10 s | Recover and deliver once. |
| 2 | 33 s | 44.999999999 s | Recover one tick before expiry. The contact at 45 s is too late. |
| 4 | 69 s | 70 s | Recover and deliver once. |
| 6 | 93 s | 105 s | Expire offline before the contact at the same tick. |

The responses for observations 2 and 6 reach the gateway while the
application is down.
Each run must count four stale results, four unknown outcomes and four
confirmed admissions. The volatile run delivers sequences 1, 3, 5 and 7.
The persistent run adds 0 and 4. Each delivered bundle crosses two
contacts with identical bytes. The destination agent must suppress
the second copy. At 121 s both stores, the application queue and the
pending request slot must be empty.

## Reusing queue and store capacity

The [capacity test](MarineDtnGatewayCapacity.test) shows why a receipt
count alone can miss a change in delivery. Reducing the gateway queue
from 102 to 101 bytes changes which readings arrive at shore, even though
both runs deliver 20. The [same link](dtn-link/ObservationBundleLink.ned)
as the restart test carries 60 observations in five 12-second cycles.
The sensor sends once a second. Each 34-byte observation becomes a
95-byte bundle with these addresses, timestamps and payload.

| Run | Queue limit | Store limit | Queue overflows | Store refusals | Unique at shore | First cycle sequences at shore |
|---|---|---|---:|---:|---:|---|
| 0 | 3 records | 2 bundles | 20 | 20 | 20 | 0, 1, 7, 9 |
| 1 | 102 B | 2 bundles | 20 | 20 | 20 | 0, 1, 7, 9 |
| 2 | 101 B | 2 bundles | 25 | 15 | 20 | 0, 1, 8, 9 |
| 3 | 3 records | 190 B | 20 | 20 | 20 | 0, 1, 7, 9 |
| 4 | 3 records | 189 B | 20 | 30 | 10 | 0, 7 |

In run 0 the queue holds observations 0, 1 and 2 until service opens
at 7.5 s. The agent accepts 0 and 1 and refuses 2. Sending the first
two bundles to shore at 8.75 and 8.80 s leaves copies in the store.
Observation 0 expires at 9 s, exactly when the gateway offers 7. The
agent can use the released space immediately.

In run 2 the queue has room for only two observations. It drops 2,
so 7 moves forward to 8.5 s, when both bundle slots are occupied.
The agent refuses 7 and accepts 8 at 9.5 s. In run 4 the queue again
holds three observations, but the store can retain only one bundle.
The same sequence patterns repeat with 12 added to each ID per cycle.

The monitor compares the generated bytes at queue admission, handoff,
UDP submission and shore delivery. It checks each request's outcome
100 ms after handoff and verifies the original eight-second deadline.
At 70 s both stores and the queue must be empty, with no pending result.
