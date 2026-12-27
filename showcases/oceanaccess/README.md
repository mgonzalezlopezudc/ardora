# What did the buoy actually receive?

Two sensors start 400 ms apart. At the buoy their packets arrive together
and neither survives. Run `Far`, `Near`, then `Collision` to see why.
`Separate` adds one frame plus a guard to the second start. The same two
identities now reach the buoy.

The core trials use fixed peers and the ARDORA dimensional acoustic medium.
Six further trials move one peer along a straight line.
The times, powers and link budgets here are synthetic test inputs.
These short controls establish a mechanism for a specified topology.
They cannot predict modem performance or delivery probability at sea.

```mermaid
flowchart LR
    A[Far sensor leaves first] -->|longer delay| C[Same arrival time]
    B[Near sensor leaves 400 ms later] -->|shorter delay| C
    C --> D[Both frames lost]
    B -->|delay departure by a frame and guard| E[Separate arrivals]
    A --> E
    E --> F[Both frames delivered]
```

## Run the comparison

Run from the repository root with matching INET and ARDORA builds.

```bash
source ./setenv
python3 showcases/oceanaccess/check.py --mode release
python3 showcases/oceanaccess/check.py --mode debug
MODE=release tests/run-test tests/protocol/oceanaccess/OceanAccess.test
MODE=debug tests/run-test tests/protocol/oceanaccess/OceanAccess.test
```

The Python checker prints a fresh directory, retains each log, scalar file
and vector file and checks radio starts and ends against application
submissions and independently calculated airtime. Use `--output DIRECTORY`
to name a new directory or `--read DIRECTORY` to repeat the reduction.
Inspect lines beginning with `OCEAN`. Peer numbers start at 1, so a line
with peer 2 corresponds to `peer[1]`. The integration checks use run 0,
seed set 0, ns simulation resolution, no warm-up and a fixed horizon
per comparison. Three extra runs must reject a zero detector window, an
impossible handshake limit and negative depth at initialization.

The controls were exercised on ARDORA base `a10da33c` with these local
additions, upstream INET `d32fbda9` and OMNeT++ 6.5.0. The comparison
uses the clock feature and IPv4. Local changes elsewhere in the working
tree were present during the runs.

## Time transfer and arrival slots

[Syed and Heidemann, §§5.1–5.2](https://ant.isi.edu/~johnh/PAPERS/Syed05a.pdf)
separate estimation of clock rate and offset. In `Fit`, peer 1 broadcasts
its local departure times at 1, 3 and 5 s. The receiver fits a straight
line from those times to its local UDP reception times. Each reception
includes a common 10 ms serialization time and 100 ms propagation. These
contribute to the intercept. Only the slope `a` is used from this fit.

The client next sends one query at local reading `q` and receives the
immediate response at reading `r`. The reference sends its response at
reference reading `s`. For symmetric paths the client's offset is
`b = (q + r)/2 − a s`. A later reading `c` maps to `(c − b)/a`.
The estimator reads local INET clock values and remote timestamps.
Neither oscillator drift nor simulator truth is an estimator input.
There is no queue or processing delay in the timing controls.
The frame timestamp points are UDP submission and complete UDP receipt.

| Control | Observable |
|---|---|
| Perfect, Free | With 1 µs ticks the separation at 3,600 s is zero or 143.999 ms for opposing ±20 ppm. |
| Fit | The +20 ppm, +250 ms client maps the fourth beacon to 14.1100002 s. Rate correction alone leaves about 250 ms of error. |
| ExactSkew, AsymmetricExact | A 20 ms extra one-way delay before stamping the probe at the reference changes mapped time by +10 ms. The delay is injected above the radio, with zero drift. |
| Expire, Refresh | A 5 s local lifetime and an ignored second reply leave the 12.5 s target unavailable. Only the third exchange restores service for the queued identity at 20 s. |
| Restart | Shutdown at 5.15 s cancels the 5.21 s probe. Restart at 5.6 s cannot replay the single trial. |

For a 1 µs tick, the endpoint difference across the 4 s fit can change
by at most 1 µs, giving 0.25 ppm slope uncertainty. From the 5.32 s midpoint
to 14.11 s this contributes at most 2.2 µs. Allow a further tick each
for the midpoint and held-out reading, rounded out to 5 µs. This bound
assumes a fixed delay, constant rate and ideal reference.

For `Far` and `Near` the links span 750 and 150 m at 1,500 m/s. The
10 s epoch leaves room for both probe exchanges in reserved intervals.
Each sender subtracts its configured propagation bound from the first-bit
arrival target and rounds the resulting local clock target up to a 1 µs
tick. The 14 µW far transmitter and 1 µW near transmitter suppress capture
under this loss model. In `Collision`, both first bits reach the buoy at
10.5 s. In `Separate`, the second arrives at 10.5101 s. The two corrected
clock cases use the same offered frames. `Fixed` uses 100 µs guard.
`Adaptive` uses twice a configured 10 µs per-link uncertainty, giving
20 µs. This is a bound-based rule with no online uncertainty estimator.
Synchronization uses separate probes every 6 s when enabled and survives
loss of a slot. The three-beacon fit cannot recover from a lost initial
beacon. The estimator assumes constant delay and constant skew. The mobile
trials below deliberately violate the first assumption.

## A hidden sender changes the handshake

`DistanceAccess` implements the no-acknowledgement waiting rule of
[Peleato and Stojanovic, §II.A and §III](https://bpb-us-e1.wpmucdn.com/sites.northeastern.edu/dist/d/10834/files/2025/10/borja-commlet.pdf)
above the immediate UDP modem. Each of the two links to peer 2 spans
75 m. Peers 1 and 3 cannot decode each other. Peer 3 sends a request
to an absent peer 4 to threaten the first exchange.

The receiver immediately clears a request. The sender removes two 10 ms
frame times from the request-to-clearance round trip, then halves it.
For estimated propagation `d = 50 ms`, maximum `T = 100 ms`, minimum
handshake `m = 160 ms` and interference margin `h = 10 ms`, the breakpoint
is `(m − min(h, frame duration, 2T − m))/2 = 75 ms`. Below it wait
`m − 2d`, otherwise wait `2(d + h) − m`, in either case strictly more
than `2h`. The receiver warns on an overheard request strictly before
`2T − m` after submitting clearance. The sender defers on a matching warning
or another clearance heard within `m` of its request.

| Trial | Expected times in seconds |
|---|---|
| Clear | Request 1, clearance 1.06, data 1.18, delivery 1.24 |
| LongWait | At 135 m, clearance 1.10, CTS received 1.20, upper branch wait 40 ms, data 1.24, delivery 1.34. Sensitivity is −70 dBm. |
| Early | Hidden request reaches peer 2 at 1.099999999. Warning reaches peer 1 at 1.159999999. Retry at 1.864999999. |
| Boundary, Late | Hidden request completes at 1.100000000 or 1.100000001. No warning. Data leaves at 1.18. |
| Lost | Ignore first clearance. Request times out at 1.22, receiver releases at 1.69, retry starts at 1.925. |

Local choices include equal-size UDP frames, one outstanding offer,
a single retry after 7T plus seeded integer jitter in [0, 10] ms,
and a conservative idle backoff on overheard control traffic. Reception
wins same-time timer ties. The retry draw for seed 0 is 5 ms. The checker
compares every modem start and the request and reservation timeouts.
This is a bounded access experiment. It does not replace the MAC or
implement the paper's acknowledgement version, full priority policy or
traffic model. Compare with [Slotted FAMA](../acousticfama/README.md).

## Escape from a depth minimum

At horizontal offsets 0, 60, 120 and 180 m the four depths are
60, 80, 30 and 0 m. Positive depth corresponds to negative local z.
With −60 dBm sensitivity, isolated HELLO broadcasts at 0.1, 0.3,
0.5 and 0.7 s reveal only adjacent bidirectional links. These transmissions
precede the offer at 1 s. The checker independently verifies each directed
edge. `Flood` and `Depth` use the existing UnderwaterForwarder with a
three-hop budget and a 150 m depth-routing range.

[Noh et al., §V.A and Fig. 4](https://ic.kaist.ac.kr/publications/papers/noh2016hydrocast.pdf)
describe finding an exit shallower than a local minimum and following an
explicit recovery path. Here a node selects one fresh, shallowest
shallower neighbor, breaking ties by lowest ID. Only the origin can
initiate recovery. Peer 1 has no shallower neighbor. Peer 2 answers the
escape request with peer 3's ID and depth from its own HELLO table. Peer
1 names that exit in the sample, peer 2 follows the instruction and peer
3 resumes greedy forwarding. A directed next hop, one seen bit per node
for the single sample, and a decreasing three-link budget limit duplicates.
This two-hop search replaces broader discovery and forwarding-set
optimization. It does not implement full HydroCast.

| Trial | Sink receipts | Radio transmissions | Interpretation |
|---|---:|---:|---|
| Flood | 1 | 3 | Both relays repeat. |
| Depth | 0 | 1 | The first relay is deeper. |
| Recovery | 1 | 9 | Four HELLOs, two search frames and three data frames. Recovery takes 104.327404 ms and delivery takes 273.280797 ms from offer. |
| Removed | 0 | 5 | −58 dBm at the relays removes the middle edge. The search times out after 300 ms. |
| Stale | 0 | 5 | All physical links remain. The 200 ms neighbor lifetime expires before the offer. |
| Shortcut | 1 | 6 | −62 dBm adds 1↔3. No recovery. |

Transmissions per delivery equal the count for the single-success cases
and are undefined for the failures. The legacy forwarding and experimental
frames differ in size. Compare forwarding work by count and airtime by duration.

## Listening and locating an event

The four hydrophones at (300,0), (0,450), (−300,0) and (0,−450) m share
the source depth. A 2 µW band-limited modem pulse starts at the origin
at 15 s and lasts 50 ms. It is an energy surrogate for a sustained
event. The detector reuses ARDORA's dimensional in-band noise and
interference integration in `measureJanusChannelPower` at 11,520 Hz over
4,160 Hz. It starts below threshold and compares consecutive 10 ms
window means against 50 pW during [15,16) s. It logs each rising edge
at the window end using local time. Any window overlapping its own
transmission is discarded and the detector resets below threshold.
Only the first edge per trial gets a report.

For range `r` in metres the synthetic direct-path power gain is
`r^(-1.5) × 10^(-1.5282278765 (r−1)/10000)`, using Thorp absorption
at the centre frequency and a 1 m reference distance. Add 10⁻¹⁵ W of
noise. The event alone yields 346.46 pW at 300 m and 178.89 pW at 450 m.
The checker compares the first full-window mean for the event,
1 µW traffic and their sum within 1 fW for log rounding.

At 300 and 450 m the first energy arrives at 15.2 and 15.3 s. Both
triggers lag by one window. In `EqualSteps`, setting the reference
distance to 450 m clamps power gain to unity at both radii. All four
detectors see the same 2 µW step plus noise and still trigger exactly
10 ms after arrival. This artificial gain removes amplitude as a variable.
The evaluator matches at most one trigger
per hydrophone through the end of received energy plus one window.
`Unaligned` delays departure by 9 ms and gives an 11 ms trigger lag.
The 1 ms `Short` control misses all four stations. `Silence` and
`OtherBand` give no triggers. `Traffic` gives four false alarms.
`Overlap` gives four matches at exactly the traffic-only times, so
all are ambiguous. In `Blank` the transmitting detector misses the
event and the others hear its transmission as three additional triggers.

Compare `BlankBefore`, `BlankAt` and `BlankAfter`. The first pulse
window at peer 2 spans [15.2, 15.21) s. Starting a transmission at
15.209999 s overlaps the last clock tick, so there is no detection.
At 15.21 s or 15.210001 s the window is complete and the detector
reports the pulse at 15.21 s. The same-time result must hold even
when the radio starts transmitting before the sampling callback runs.

`Locate` sends reports over the same acoustic path to a collector
at (150,150) m. The offline solver uses only reports received there
and the configured array geometry. It searches both horizontal axes
from −200 to 200 m in 50 m steps. For each candidate it subtracts
predicted propagation from each mapped trigger. The inferred epochs must
span at most two windows plus 5 µs per clock. Exactly one candidate
survives at (0,0), giving zero grid error. This establishes uniqueness
on the declared grid only. `Missing` and `ExpiredSurvey` lack four
valid reports. `Ambiguous` puts all receivers on one axis and moves the
event to (0,150) m. Both that point and its reflection survive. Score
these three cases as unresolved, independently of position error.

## What changes when one peer moves?

The following trials use INET LinearMobility along positive x. The medium
samples endpoint positions when transmission starts and holds the delay
constant for that frame. These are starting controls for U31–U33. They
do not include Doppler, currents, electrical sleep transitions or the
candidate protocols.

* **U31, synchronization.** In `Receding` the client starts 150 m away and
  moves at 1.5 m/s. Each second adds 1 ms of delay. The beacon slope
  therefore includes both motion and oscillator rate, approximately
  1.001 × 1.000020. The client estimates +1,020 ppm despite a +20 ppm
  oscillator. After two exchanges the mapped fourth reception is 2.846 ms
  early. In `Superseded`, the second reply at 11.457551215 s moves the
  planned slot into the past. The client counts one missed opportunity
  and cancels the old release. This exposes the changing-delay problem
  discussed in [MU-Sync, §5.2](https://pws.npru.ac.th/nitthita/data/files/WUWNet2008.pdf).
* **U32, access.** Move the far sender of `Fixed` at 1.5 m/s. In
  `MovingPair` the near frame arrives 4.031 ms before the far frame and
  they overlap. Neither arrives intact. `MovingGuard` increases the guard
  from 100 µs to 16 ms. The near frame starts arriving 11.868 ms after
  the far one, leaving 1.868 ms clear. Both arrive intact. Each trial
  consumes ten 10 ms transmissions including eight synchronization
  frames. A [comparison of R-MAC and UWAN-MAC](https://researchonline.gcu.ac.uk/ws/files/24494456/A.Shahrabi_1570276628.pdf)
  motivates measuring listening windows as well as transmitted airtime
  before drawing any energy conclusion.
* **U33, routing.** Peer 3 moves at 3 m/s from x = 120 m. At 15 s it is
  105 m horizontally from peer 2. `Departing` uses HELLOs from the first
  second with a 20 s lifetime. Peer 2 still offers the old route and
  transmits into a broken link. `Rediscover` shifts all four HELLOs by
  14 s. Peers 2 and 3 no longer hear one another. The origin times out
  and saves three transmissions (five instead of eight). Both fail to
  deliver. This isolates the cost of stale information before adding
  [VAPR directional beacons](https://ic.kaist.ac.kr/publications/papers/noh2012vapr.pdf)
  or residual-energy scoring.

## Local wire format and extension points

[OceanPeer](../../src/ardora/applications/oceanaccess/OceanPeer.cc)
binds UDP port 5980 on the one-interface hosts. Every broadcast contains
four one-byte fields (version 1, type, sender, intended recipient with
zero for all), then three unsigned 64-bit big-endian words. Unused
words are zero. With IPv4/UDP, the MAC and the physical header there
are 28 + 28 + 23 + 12 = 91 bytes. At 72,800 bit/s and zero preamble
this takes 10 ms. The radio sends serialized bytes. The native fixture
checks literal beacon and response vectors, plus rejection of a truncated
query, zero query sequence and nonzero reserved word. Detectors without
a reference mapping send the local reading, zero mapped time and a clear
validity bit. An ideal local clock in a test does not establish a mapping.

| Type | Words in order |
|---|---|
| 1 beacon, 2 query | Sequence starting at 1, sender clock ns |
| 3 response | Query sequence, reference reply clock ns |
| 4 scheduled sample | Source identity |
| 5 pulse | No payload fields |
| 6 detector report | Local ns, mapped ns or zero, twice window ns plus validity bit |
| 7 HELLO, 8 escape | Local depth mm |
| 9 path | Exit ID, exit depth mm |
| 10 sample | Origin, remaining hop budget, forced exit or zero |
| 11–14 request, clearance, warning, data | Attempt starting at 1 |

A concrete peer supplies start, timer and frame handlers. The base owns
one timer per kind, cancels all on stop or crash and leaves a restarted
trial inert. Start a fresh run for a fresh observation. These private
messages neither carry the maritime observation header nor claim wire
interoperability. The measurements cover link timing and frame counts.
They do not estimate electrical energy or perform species classification.

See the [offline algorithm comparisons](pilots.md) for U31–U33 clock correction, receiver energy and relay choices on these captures.

For over-the-air clock, wake, reservation and routing controls, run the
[live acoustic trials](live.md). The [observatory](../autonomousobservatory/README.md)
uses the clock exchange to decide whether the vehicle can offload.

For a two-level hierarchy with refresh and INET clock discipline, see the [MU-Sync experiment](musync.md).
