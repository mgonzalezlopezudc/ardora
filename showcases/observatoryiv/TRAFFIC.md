# How eight vehicles share two berths

The planner admits a trip only if the vehicle can return, clear its
berth before the next wave and keep the required distance from its peers.
An alarm can cancel collection while the vehicle is under way. The other
seven vehicles keep their reservations.

## Why departure time matters

Consider two vehicles leaving opposite berths for sectors 5 and 2 in
still water. Launching together gives a closest approach of 3.773 m.
With perfect positioning this leaves 1.773 m beyond the two 1 m exclusion
radii. Allow each vehicle up to 2 m of position error and the required
distance becomes 6 m. Delaying the second launch by 10 s raises the closest
approach to 10.301 m. Neither vehicle needs a different destination.

[Traffic.h](../../src/ardora/applications/observatoryiv/Traffic.h) checks
each overlapping pair of straight or stationary segments. During their
common interval the relative position changes from **r** to **r** + **d**.
The closest point occurs at fraction
`clamp(−dot(r,d) / dot(d,d), 0, 1)`. If **d** is zero the distance is
constant. A shared endpoint counts even when the overlap lasts zero
seconds. For each vehicle, `margin` is the minimum centre distance minus
`2 + 2 × uncertainty` in metres. It is infinite when no peer is present.
A negative margin rejects a candidate. The uncertainty is an assumed
bound on each vehicle's position error throughout the trip.

## Geometry and operating limits

* Use [Observatory III](../observatoryiii/README.md) route 2 with eight
  sectors. Coordinates are metres east, south and down from the E4CO
  chart datum. Sector k is at (−140 + 360k/7, −630 − 45(k mod 4), 7).
  Zero-based site i lies in sector i mod 8. Its row index q = floor(i/8)
  sets offsets (5(q mod 8) − 17.5, 5 floor(q/8) − 17.5, 3).
  Vehicles 0–3 use (−140, 0, 5), vehicles 4–7 use (220, 0, 5).
  Gateways are 20 m south of the berths. Transfers use the berth position.
* At initialization the planner checks all 512 instruments against the
  [chart](../coastalchannel/README.md) and validates all 16 possible
  berth-to-sector tracks. Every inbound leg and reversal retraces part or
  all of a validated segment. Boxes around subsegments up to 4 m long
  include 3 m on all sides for the full operating envelope. Each box
  spans at most 10 m per horizontal axis. E4CO raster cells exceed 11 m,
  so the box corners cover every intersected cell. The shallowest bed
  must be deeper than the deepest point of the box. The upper face must
  remain below the model surface at depth zero. Chart gaps fail validation.
* Current **c** is horizontal and constant during a wave. Given unit
  direction **u**, solve `|speed × u − c| = 1.5 m/s` for positive ground
  speed. Compute outbound and inbound durations separately. A current
  above 0.5 m/s, position error bound above 2 m or lost fix (positive
  infinity) holds all assigned vehicles on deck. Supply fresh conditions
  at the next wave. These are scenario limits, independent of the chart.

## Booking and recovery

The caller supplies distinct sector assignments or −1 for idle vehicles
at intervals of 10,800 s or longer. A common controller examines vehicles
in index order. It reserves the first 20 s of egress and the last 20 s
of return through the end of charging. If another booking blocks the
approach, delay launch on deck until the first 10 s slot after the
conflict. For a close pass, try the next 10 s slot. Recheck the whole
trip each time. The `conflicts` counter records rejected candidates,
including booking conflicts. If the trip would reach the wave cutoff,
hold the vehicle on deck. After the booked interval the model removes
the vehicle from the water. Waiting on deck and returning directly to
a booked berth make `returned` and `chargeStart` coincide.

The single emergency control raises an alarm halfway along the selected
outbound leg. The vehicle tries to turn back immediately, then checks
later return slots while holding position at the turn. Its return must
be no later than its original booking. If none fits, the vehicle follows
the original cleared track and waits out the service interval without
collecting. Either response marks the task incomplete. A turn requires
enough navigation and propulsion capability to follow the cleared track.

For example, assign vehicle i to sector i with 0.08 m/s current on
each horizontal axis, 0.15 m position uncertainty and 600 s each for
collection and berth service. Times are seconds from wave start.

| Vehicle 0 | Turn or arrival | Start return | At berth | Berth free | Energy to berth |
|---|---:|---:|---:|---:|---:|
| Ordinary trip | 444.33 | 1044.33 | 1443.61 | 2043.61 | 34.61 kJ |
| Alarm | 222.17 | 962.17 | 1161.80 | 1761.80 | 17.57 kJ |

Immediate recovery would block later launches. The alarmed vehicle waits
740 s before returning. Propulsion draws 40 W for 421.80 s of motion,
and the 0.6 W hotel load continues throughout the 1161.80 s away from
the berth. This comparison excludes communication, charging and time
on deck. An alarm on vehicle 1 instead preserves its original track.

## What the deployment checks

The [90-day study](deployment.cc) uses a rotating 0.08 m/s current,
600 s for collection and a 610 s berth reservation. In wave k of each
240-wave cycle, the current points at 0.31k radians from east toward
south. Wave 81 triggers a single alarm on the vehicle indexed by the
seed modulo 8. The 0.15 m position allowance requires at least 2.30 m
between vehicle centres. The reported `clearance` is this centre distance
before subtracting the allowance and exclusion radii.

With all eight vehicles assigned, testing all eight alarm identities
on each of the three alarm waves gives 741 schedules across 720 waves.
Closest approach was 4.327 m. The longest trip needed 1043.51 s of
propulsion against a 1200 s budget. The last berth reservation ended
5583.51 s into its wave. Of 24 alarm cases, six turned back immediately,
15 waited first and three retained their original tracks. These are
deterministic controls. The number of cases in each category depends
on the chosen assignments and alarm identities.

The guarantee covers these point trajectories under bounded position
error and the stated current model. It assumes precise timing, instantaneous
turns, no extra thrust cost for station keeping and a common schedule.
Unexpected changes to current or navigation after launch, untracked
obstacles, mechanical capture and simultaneous emergencies remain outside
the model. The chart and these tests are unsuitable for navigation.

## Run the controls

From the repository root, with a C++17 compiler and the checked-in chart,
run the following commands.

```bash
work=$(mktemp -d)
c++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Werror -Isrc \
    showcases/observatoryiv/traffic_test.cc -o "$work/traffic"
"$work/traffic" showcases/coastalchannel/channel-v3.txt
```

[The test](traffic_test.cc) checks crossing, head-on, endpoint,
stationary and disjoint encounters, the neighbouring shoal, invalid
assignments, a lost fix, excessive flow, an overlong trip and a return
to service. Eight cyclic assignments, four currents and all eight alarm
choices give 256 single-alarm cases at the maximum uncertainty. Each
case checks track continuity, through-water speed, reservations,
clearance, peer schedules and a full-battery motion and recharge ledger.
For the 741 deployment schedules the test independently minimizes centre
distance by ternary search on each common segment interval. The result
must agree with the projection formula within one micrometre.
