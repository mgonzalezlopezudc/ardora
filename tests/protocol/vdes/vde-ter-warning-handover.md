# Which shore controls the ship during warning recovery?

In [Recovery](../../../showcases/maritimeservices/README.md), the ship
hears the eastern station well before it can use that station's bulletin.
The [handover test](M20922VdeTerWarningHandover.test) follows the ship
from departure to 491 s, after the eastern station replies.
Run both cases in each build from the ARDORA root.

```bash
source ./setenv
MODE=release tests/run-test tests/protocol/vdes/M20922VdeTerWarningHandover.test
MODE=debug tests/run-test tests/protocol/vdes/M20922VdeTerWarningHandover.test
```

| Checkpoint | Run 0, normal reception | Run 1, seven missing eastern endings |
|---|---|---|
| 4.8 s | West first applies | Same |
| 300 s, inside both areas | West remains selected despite east's higher priority | West remains selected |
| 388.450 s | West still applies | Same |
| 388.451 s | No applicable board | Same |
| 388.8 s | East applies | No applicable board |
| 432 s | East remains selected | East first applies |
| 477.6 s | Eastern downlink reservation on channel 7 | Same |

Both runs receive nine four-fragment broadcasts per shore. Run 1 drops
the first seven eastern Message 22 fragments between the ship's radio
and its medium access control module. The eighth eastern broadcast
starts in frame 178 and ends in 179. Selection becomes possible at
frame 180, or 432 s. The test samples one simulation tick before,
at and after each of the three expected selection times. The loss is
deliberate. Radio propagation and vessel motion remain unchanged.

The MAC announces a direct change of controller once, at 388.8 s in
run 0. Run 1 has a gap with no selected controller. Acquiring east
at 432 s is a new acquisition and produces no handover notification.
Both runs use the scheduled query at 470 s. The separate
[recovery test](M20922VdeTerWarningRecovery.test) compares that
schedule with an application that queries on the notification.

## Why these boundaries?

[ITU-R M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en)
Annex 4 §4.3 calls for coordinated, mutually exclusive service areas.
Annex 6 §3 and Figure 65 address the conflicting-area case. The ship
should keep the bulletin already in use until it leaves the overlap.
This explains why the eastern priority of 0 does not displace western
priority 1 at 300 s. Annex 4 §4.13 describes bulletin validity and use
in the following frame.

The probe compares Messages 20, 21, 21 and 22 with fixed header and
payload expectations derived from Annex 4 §§4.9.7–9 and Tables 43–44,
47–48. The unsigned 117-byte payload has 38 common bytes, nine area
and priority bytes, then 70 zero bytes. The two longitude edges are
−5026 for west's eastern limit and −5030 for east's western limit, in
tenths of an arcminute. The probe also compares each selected version's
reception time with the first complete bulletin actually passed to the
ship. Repeats must leave that time intact.

The ship moves east at 9.5 m/s from 360 s. On this WGS84 track the
longitude rounded to 1/10000 arcminute changes from −5026000 to
−5025999 near 388.450376 s. This puts the ship just outside the
inclusive western limit. ARDORA reevaluates selection on 2.4 s frame
boundaries. The gap until 388.8 s is specific to this trajectory.

The ship's reservation map records western logical channel 3 in frames
51 and 162 and eastern channel 7 in frame 199. The probe checks the
three-frame reservation window and confirms that a downlink reservation
does not authorize an uplink on the same slot. Frame 162 illustrates
why a reservation alone cannot prove reception. The western grant
precedes the change of shore, but the ship leaves the western area
before its assigned data frame begins. These observations concern
bulletin applicability and reservation state. They do not measure
the ship's warning display, authenticate bulletins or establish
whether a previously scheduled reply was transmitted.
