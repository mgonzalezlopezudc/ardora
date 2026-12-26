# Four-service observation selection

The [gateway protocol test](MarineUnifiedGateway.test) checks the private
application contract of `MarineUnifiedMultiBearerGateway`. The gateway must
score four services for the same observation, keep the satellite and terrestrial
requests independent, and preserve the original bytes at both shore consumers.
The [production configuration](../../../showcases/maritimegatewayvde/unified/omnetpp.ini)
supplies the radio links, VDE services and bundle agents.

## What changed

The satellite and DTN gateway types previously extended the UDP and
terrestrial gateway separately. Neither could issue both satellite VDE and
BPv7 requests. The combined type was absent, so the parent tree cannot
instantiate this test. Existing satellite and bundle fixtures exercise
their respective paths independently.

The unified gateway and satellite gateway each construct a satellite
service that owns the SAT socket and duplicate history. The original DTN
gateway has no satellite service. The shared queue passes one candidate
index through all four readiness checks, including lifetime and
outstanding-request constraints.

The optional freshness policy estimates a local generation-time advance.
For each ready observation, subtract the newest generation time previously
handed off for its source from the candidate's generation time and floor the
gain at zero. The initial reference is zero. Ties follow arrival order.
The test reserves every second handoff for the oldest eligible observation.
Neither a bundle admission nor a radio acknowledgement proves delivery.

## Six opportunities

The simulation runs for 123 s with seed set 0. Source 42 sends sequences
0 through 4 at 63, 66, 69, 72 and 75 s. Source 43 sends sequence 0 at
70 s. The synthetic delay estimates make BPv7 the first choice, then SAT,
UDP and TER in that order. The gateway must leave two seconds between
handoffs. The readiness mask uses UDP 1, TER 2, SAT 4 and DTN 8.

```text
 Time    Gateway       BPv7       Satellite     UDP      Terrestrial    Mask
 74 s    42/3 --------> admit                                           15
 76 s    42/0 -------------------> pending                               7
 78 s    43/0 --------------------------------> send                     3
 80 s    42/1 -----------------------------------------> request         2
 82 s                   contact opens
 82 s    42/4 --------------------------------> send                     3
 84 s    42/2 --------------------------------> send                     3
 96.421 s                          shore receives 42/0
101.192 s                          satellite service completes
```

The DTN admission window closes at 75 s. Its separate onward contact opens
at 82 s for the record already admitted at 74 s. The older 42/0 uses the
reserved FIFO opportunity at 76 s. At 78 s, 43/0 advances its own source
reference by 70 s, more than the three seconds offered by 42/4. The SAT
request is still pending when terrestrial VDE accepts 42/1 at 80 s, during
a gap in the UDP window.

The observer checks the handoff time, source, sequence, bearer and mask at
every opportunity. It matches each asynchronous completion to its service
and request identifier, checks the complete wire bytes against the original
offer and requires one receipt at the intended shore consumer for every
source and sequence. A missing, repeated or corrupted record fails the test.

Release and debug runs both delivered all six observations. Five arrived
at the direct shore sink and one at the bundle sink. The satellite receipt
preceded service completion by about 4.77 s. The times in the diagram are
rounded to the nearest millisecond. This fixture covers deterministic
scheduling over synthetic channels. It does not validate the probabilities,
estimate receiver age from feedback or exercise failover after a service
refusal.

## Two failed paths and a later bundle contact

The [fallback test](MarineBearerFallback.test) separates radio success
from delivery to a shore application. Source 42 sends readings 0 and 1
at 63 and 66 s. Each travels to the gateway over both optical and
acoustic links. The gateway offers the two copies one microsecond
apart, before a receipt could confirm the first copy.

At 64 s, direct UDP and terrestrial VDE are ready. The gateway uses
both. The terrestrial radio transfer succeeds in all six runs, but
its bridge still has to forward the reading over UDP. An unbound
destination port at that last hop causes a socket error at the bridge.
The direct path can fail independently at its own destination port.

At 67 s, direct UDP and DTN are ready for reading 1. The gateway can
diversify this reading's second copy. It does not retransmit reading 0.
The table lists the sequence numbers received by each application.

| Run | Unbound shore ports | Second copy of reading 1 | UDP sink | DTN sink |
|---|---|---|---|---|
| 0 | Neither | DTN, contacts at 68 and 69 s | 0, 0, 1 | 1 |
| 1 | Direct UDP | DTN, same contacts | 0 | 1 |
| 2 | Direct UDP and VDE bridge | DTN, same contacts | None | 1 |
| 3 | Both | UDP, DTN prediction equals expiry | None | None |
| 4 | Both | DTN, contact at expiry | None | None |
| 5 | Both | DTN, contact 1 ms before expiry | None | 1 |

Reading 1 expires at 76 s, ten seconds after generation. At the second
handoff at 67.000001 s, a predicted DTN delay of 8.999999 s places
arrival exactly at expiry. Run 3 therefore keeps UDP. The other runs
shorten the prediction by one picosecond. Runs 4 and 5 then test
whether the actual contact opens in time to deliver the stored bundle.

In run 0 the UDP sink counts two unique readings and one duplicate.
In runs 0–2 the destination bundle agent suppresses the repeated bundle
before the DTN sink sees it. The two applications keep separate histories,
so both can count reading 1 as unique. A receipt for an observation sent
twice cannot tell the gateway which copy arrived. The test checks that
these receipts do not credit either path.

## Learning from receipts after joint outages

The [outage test](MarineBearerOutages.test) follows 28 readings through
four interruptions of both UDP and DTN service. Each run uses the same
mix of faults in a different order. Seeds 7, 13, 31 and 61 determine
how many readings expire during each interruption, when service reopens
and when the next bundle contact occurs. The gateway chooses one path
per reading. Terrestrial and satellite VDE stay closed.

The gateway ranks ready paths by estimated delivery probability per
joule. UDP costs 1 J per attempt and DTN costs 2 J in this test. Each
probability starts at 1. A timely receipt gives the new observation
three quarters of the weight and the previous estimate one quarter.
A timeout leaves one quarter of the old probability. These are test
settings chosen to make the next decision observable.

For example, seed 7 starts with readings 0, 1 and 2 expiring in the
queue. Reading 3 is still fresh at reopening.

| Time | Observation | Consequence |
|---|---|---|
| 74.25 s | The gateway sends 3 over UDP. Shore receives it within 1 ms. | The return link holds up its receipt for 1.85 s. |
| 75.25 s | Confirmation of 3 times out. | UDP scores 0.25 per joule. DTN still scores 0.5. |
| 76 s | The gateway selects DTN for 4. | The bundle agent accepts 4 immediately. Shore has yet to receive it. |
| 76.10 s, rounded | The receipt for 3 reaches the gateway. | It must leave the pending confirmation for 4 unchanged. |
| 77 s | Confirmation of 4 times out. | The DTN score falls to 0.125 per joule. |
| 77.25 s | The bundle contact opens. | Shore receives 4, but its receipt is late. |
| 80.25 s | Both paths are ready for 5. | UDP wins. A timely receipt for 4 would have kept DTN ahead. |

Each recovery ends with a successful delivery on DTN alone and then
UDP alone. Two interruptions delay a return packet and two suppress
it. Across the four recoveries, one first bundle contact is early,
two are late and one opens at expiry. The test compares queue changes,
payload bytes, handoffs, admission replies and sink arrivals by identity.
It checks receipt arrival times from the gateway UDP input vector and
verifies both final probability estimates. The seeded schedules cover
specific fault combinations. They do not estimate outage frequencies.

## Reproduce

From the ARDORA root with both build modes available, run the four-service
control, the six fallback cases and the four outage sequences.

```sh
source ./setenv
for mode in release debug; do
    MODE="$mode" tests/run-test tests/protocol/maritime/MarineUnifiedGateway.test \
        tests/protocol/maritime/MarineBearerFallback.test \
        tests/protocol/maritime/MarineBearerOutages.test || exit 1
done
```
