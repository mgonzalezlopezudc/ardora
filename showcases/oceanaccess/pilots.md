# Three decisions to replay before changing the modem

The two-pass clock fit separates most of the apparent drift from motion.
Reserving a slot helps the overlapping pair but costs energy when the
frames already arrive separately. A route based on distance in hops can
escape the depth minimum even when the deeper relay has little energy.

Use [pilots.py](pilots.py) on a fresh [Ocean Access](README.md) capture
from the repository root. Repeat with debug in a separate directory.

```bash
source ./setenv
out=$(mktemp -d)
python3 showcases/oceanaccess/check.py --mode release --output "$out/trials"
python3 showcases/oceanaccess/pilots.py "$out/trials"
```

These are offline algorithm comparisons on nine run-0 captures. The
release and debug reductions agree. No changed decision feeds back into
INET. The replay cannot establish end-to-end protocol performance.

## U31 · How much drift is motion?

Use the first two query/reply exchanges from stationary `Expire` and
moving `Receding`. Both have a 20 ppm client starting 250 ms ahead.
The replay deliberately includes the second reply that `Expire` received
and ignored. Each client query carries its local send time T1. The
reference replies immediately with T2 = T3. The receive log omits the
client's local T4. The fixture converts the recorded receipt time to a
synthetic client reading using the configured initial offset and whole
microsecond ticks at 1.000020 times nominal rate. It checks this model
against both transmitted timestamps and the held-out local reading to
one tick. This reconstruction limits the independence of the test.

The estimator receives only these four timestamps per exchange. Apply
[MU-Sync §4.2, equation 2](https://pws.npru.ac.th/nitthita/data/files/WUWNet2008.pdf)
with the client initiating. Fit T2 against T1 to get slope a, estimate
each one-way delay as ((T4 − T1) − (T3 − T2)/a)/2, then regress T2 on
T1 plus that delay. The resulting line maps client readings to reference
time. The immediate reply cancels the turnaround term, so a separate
nonzero-turnaround example checks its sign and scale. The two points
determine a line exactly. There is no statistical confidence estimate.

| Capture | Inferred client skew | Delay growth | Fourth beacon error |
|---|---:|---:|---:|
| Expire | 20.000 ppm | 0 ms/s | +0.200 µs |
| Receding | 20.480 ppm | 1.000480 ms/s | −62.091 µs |

The original moving beacon fit had −2.846 ms error at that same held-out
receipt. The residual is consistent with unequal outward and return
ranges. Movement at 1.5 m/s over about 120 ms adds 0.18 m, or 120 µs
of propagation, and the midpoint uses half that difference. No parameter
distribution phase, random turnaround or multihop synchronization runs.

## U32 · Does a reservation pay for itself?

Both records are pending before a steady-state cycle from 8 to 12 s.
Take candidate departures from `Collision` or `Separate` and the 500 and
100 ms path delays from isolated queries in `Fixed`. Each frame occupies
10 ms. Reuse the same two identities and earliest departures in both
schedules. The [comparison of UWAN-MAC and R-MAC, §§III–IV](https://researchonline.gcu.ac.uk/ws/files/24494456/A.Shahrabi_1570276628.pdf)
supplies the scheduling mechanisms and 2 W transmit, 0.75 W receive
and 8 mW sleep sensitivity values. These powers have no calibration
against the simulated modem.

* With known periodic arrivals, open the receiver 1 ms early and close
  it 1 ms late. Merge overlapping windows. Any positive data overlap
  loses both frames. A one-nanosecond overlap and exact contact test the
  boundary.
* With reservations, listen for requests at 8.50 and 8.52 s and transmit
  grants at 8.56 and 8.58 s. Check that the grant reaches each sender
  before departure. Keep the first arrival and delay the second to at
  least 20 ms after the first. Acknowledge each accepted frame starting
  20 and 40 ms after the last arrival starts. Check half-duplex exclusion.

| Offers | Schedule | Receipts | Listening | Sink transmit | Sink energy |
|---|---|---:|---:|---:|---:|
| Collision | Periodic | 0 | 12 ms | 0 | 0.0409040 J |
| Collision | Reserved | 2 | 48 ms | 40 ms | 0.1472960 J |
| Separate | Periodic | 2 | 22.1 ms | 0 | 0.0483982 J |
| Separate | Reserved | 2 | 48 ms | 40 ms | 0.1472960 J |

The schedule and guard values are local choices. Only sink time is
integrated, with all remaining time charged as sleep. Control delivery
is ideal. Startup, sender energy, overhearing, sleep transitions and
backoff could change the ordering. Neither schedule models a full MAC.

## U33 · Can a better battery overcome a depth minimum?

Replay directed HELLO receipts at 1 s. Retain a link only when both
sides heard fresh announcements. Expiry excludes equality and is tested
one nanosecond either side of the change. The routing policies use that
same graph. Both select one relay and reject repeated nodes.

* Inspired by [VAPR](https://ic.kaist.ac.kr/publications/papers/noh2012vapr.pdf),
  propagate ideal sink hop counts by synchronous rounds. Require a
  strict decrease and break ties by depth then station number.
* Following the [EEDBR description](https://mdpi-res.com/d_attachment/information/information-08-00003/article_deploy/information-08-00003-v2.pdf),
  require a shallower neighbor and prefer higher advertised energy.
  Attach synthetic residual joules (9, 5, 2, 10) to the four stations'
  HELLOs offline. These values were never carried on the wire.

In `Recovery`, hop counts send 1 → 2 → 3 → 4 while strict depth progress
stops at peer 1. Both use 1 → 3 → 4 in `Shortcut`. Neither can route
from 1 in `Removed` or `Stale`. Start instead at peer 2 in `Shortcut`.
The energy rule takes 2 → 1 → 3 → 4. Lowering peer 1 from 9 to 1 J
switches to 2 → 3 → 4, saving a hop. These are path choices. Real
advertisement delivery, sequence aging, opportunistic suppression,
battery depletion and network lifetime require separate experiments.
