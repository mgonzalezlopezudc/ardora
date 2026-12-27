# Live acoustic controls for clock, access and routing decisions

These deterministic trials put control and data packets through the same
INET UDP, acoustic modem and propagation path as the Ocean Access showcase.
They exercise selected mechanisms from five papers. They are **not complete
implementations or conformance tests** of those protocols. The receiver's
radio actually sleeps in the access cases, and changed forwarding decisions
feed back into subsequent packet transmissions. Run from the repository root:

```bash
source ./setenv
python3 showcases/oceanaccess/live.py --mode release --output /tmp/ocean-live-release
python3 showcases/oceanaccess/live.py --mode debug --output /tmp/ocean-live-debug
```

Each output directory must be new. It retains the run logs and scalar/vector
files, and `results.json` records the seed, mode, library hash, packet
submissions and scalar results. The script checks delivery, routes, clock
error, lost controls and stale advertisements. These are one deterministic
geometry and seed, not estimates of network performance.

## Motion and clock fit

The client sends two acoustic queries; the reference replies at reception.
The client records its own send and receive readings and receives the
reference's receive timestamp. Immediate response makes reference receive
and send timestamps equal. Following [MU-Sync §4.2, equation 2](https://pws.npru.ac.th/nitthita/data/files/WUWNet2008.pdf),
the client estimates half the round-trip interval for each exchange and
fits reference time against its own send time plus this delay. It emits
`clockFitReady` after two valid replies; an unavailable first reply prevents
a fit. The holdout at 15 s uses simulation truth only for evaluation. The
stationary case has 20 ppm client drift and a 250 ms initial offset; the
moving case adds 1.5 m/s recession. The acceptance limits are 1 µs and
100 µs respectively. Fixed serialization is included in the half-round-trip
estimate. Unequal outward and return ranges create a moving residual.

This is a two-point, single-hop, immediate-reply subset. It does not model
MU-Sync's full timestamp exchange, nonzero turnaround, multihop synchronization,
uncertainty bounds, refresh or expiry; its fit must not be used as evidence of
complete MU-Sync behavior. The loss case suppresses the reply at the client,
after receipt. Both replies arrive over the air. The count used by the
fit measures the contiguous prefix, which stays at zero after losing the
first reply. For clock discipline see [the cluster trials](musync.md).

## Wake and reservation

The [UWAN-MAC and R-MAC comparison, §§III–IV](https://researchonline.gcu.ac.uk/ws/files/24494456/A.Shahrabi_1570276628.pdf)
describes periodic wake-up and reservation approaches. The fixture repeats
two cycles six seconds apart. In each, the sink first broadcasts its next
wake time. Each sender learns
the schedule from that acoustic announcement and subtracts a configured path
delay to time its departure. The sink then wakes for a 40 ms window
around two simultaneous arrivals. Suppressing announcements prevents data
transmission. Both frames collide; separating the second
by 15 ms delivers both. In the reservation case the sink instead remains
awake from 1 to 5 s in each cycle. It receives two requests and assigns slot
numbers in their arrival order in addressed grants. A sender uses the measured
request/grant round trip, less the configured 20 ms total frame airtime, to
estimate its path delay. It subtracts this estimate from the arrival time
indicated by the slot number and shared cycle epoch. Each sender transmits
only after receiving its grant; both packets arrive in each cycle. The sink
acknowledges each data frame;
senders cancel their acknowledgement timers upon reception. Suppressing grants
causes both senders to time out without sending data. Suppressing
acknowledgements still delivers data but triggers an acknowledgement timeout
at each sender.

The slot spacing and shared epoch are configured, and the 10 ms control frame
length is assumed rather than learned. The wake announcement carries an
absolute time on a shared simulation clock;
propagation estimates are configured. The acknowledgement uses the same wire
shape as CTS and is distinguished by sender state. There are no transaction
IDs, retry, contention recovery, clock acquisition or access energy model.
The listening windows are imposed directly on the radio. These experiments
therefore demonstrate wake-up and request/grant causality, not UWAN-MAC or
R-MAC state-machine coverage or comparative energy efficiency.

## Rank and energy

Peers broadcast depth, residual energy and sink rank over the acoustic
link. Residual energy comes from each host’s INET `SimpleEpEnergyStorage`; a
state-based radio consumer drains it. Advertisements quantize down to 0.01 J.
In the [VAPR](https://ic.kaist.ac.kr/publications/papers/noh2012vapr.pdf)-inspired
case, the sink advertises rank zero; each other peer updates its rank from
fresh received advertisements, then forwards each sample to a fresh
neighbor with lower advertised rank. Two distinct sample IDs follow the same
route. At the depth minimum the observed route
is 1 → 2 → 3 → 4. In `LiveStale` the ranks reach 3, 2, 1, 0 before
the 1.2 s lifetime expires at the origin and prevents forwarding. Under the
[EEDBR](https://mdpi-res.com/d_attachment/information/information-08-00003/article_deploy/information-08-00003-v2.pdf)-inspired
rule, a node selects the highest advertised energy among strictly shallower
neighbors. From peer 2, lowering peer 1's advertised energy changes the route
from 2 → 1 → 3 → 4 to 2 → 3 → 4. Each node accepts each sample ID once and its
hop budget bounds forwarding. An injected duplicate reaches the first relay
but is not forwarded a second time.

Initial capacities and radio power values are sensitivity choices, not calibrated
battery measurements. The storage integrates radio consumption, and the checks
confirm residual energy falls and that the on-air value matches the first
reading. This does not model other loads, battery chemistry or lifetime.
Advertisements have a local receive-time expiry but no sequence numbers;
there is no reordering, periodic operation after four rounds, link symmetry
check, recovery after topology change, opportunistic forwarding timer or
candidate suppression. The duplicate cache lasts for the run and the two IDs have one origin. The
bounded single-path rules capture selected
rank/energy decisions, not full VAPR or EEDBR. Freshness limits and duplicate
suppression do not prove loop freedom under arbitrary changing advertisements.
