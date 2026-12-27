# VII fleet decision controls (U93–U94)

These four deterministic controls show how receipt timing, a vehicle loss and a conservative location bound affect a small fleet. They are **not** the annual VII campaign, an OMNeT++ simulation, a field validation or evidence that the full U93/U94 work is complete. The [native fleet allocation and formation studies](../../../../showcases/maritimecooperation/FLEET-AUTONOMY.md) and [native energy and shared docking study](../../../../showcases/maritimecooperation/ENERGY-SHARED-DOCK.md) cover different mechanisms; their results are not imported here.

Run from the checkout root with Python 3.10 or later:

```sh
python3 -m unittest discover -s showcases/observatoryvii/missions -v
python3 showcases/observatoryvii/missions/run.py /tmp/vii-fleet-new
```

The second command requires a new output directory. [results](results/) contains the four full decision traces, summaries and SHA-256 source hashes for the run recorded here. Times are integer minutes from the common start; the fixed end is 80 minutes. Coordinates are local kilometres in a flat plane; base is the origin. They do not represent a geographic deployment.

## Setup and decision rules

One AUV, glider and USV start at base, with illustrative speeds 1, 0.5 and 1.5 km/min and propulsion costs 12, 5 and 18 J/km respectively. Initial energies are 500, 300 and 700 J. Each assignment and the return command cost 4 J. There is no hotel, radio, sensing, charging or energy recovery model. The first inspection is received at minute 0; three distinct event observations are acquired and normally received at minute 2. At minute 5 a received position update interrupts event-c and changes its destination from (6, 6) to (6, 7) km. Assignments prefer the sector owner, then nearest available vehicle, then identity. Each task has at most one owner and a vehicle at most one task. An idle vehicle can only act after receipt; the delayed control receives event-a at minute 12 instead of minute 2. The glider is lost at minute 4 except in the no-loss control, and its incomplete assignment becomes pending.

Before assignment the controller requires the direct trip plus return, with twice the configured position-error radius added to energy cost, to fit the remaining energy after assignment and return maneuver charges. The excess path over direct return must be at most 20 km. At minute 45 all surviving vehicles interrupt any incomplete task and return. Motion advances at most one minute of configured speed per step, with arrivals at step boundaries. This coarse timing rounds arrivals up to the next minute. No new task is assigned after the return decision.

Two stationary gateways at (2, 0) and (8, 0) each have a 4 km contact radius. Gateway selection is nearest reachable gateway, with the configured error radius subtracted from the range. A gateway change or loss is logged. At minute 8 a reachable vehicle logs a rendezvous opportunity; there is no separate vehicle-to-vehicle rendezvous planner or actual data transfer. The base case uses a 0.25 km error radius; the deliberately extreme uncertainty control uses 20 km. Coordinates here are both the movement truth and controller's nominal location: the radius is a feasibility margin, not an actual localization estimator or sampled position error.

## Observed outcomes

| Control | Completed / offered | Event-a arrival | Event-b owner and arrival | Event-c arrival | Returned / surviving |
|---|---:|---:|---|---:|---:|
| Loss | 4 / 4 | 8 | USV, 8 | 13 | 2 / 2 |
| No loss | 4 / 4 | 8 | glider, 14 | 9 | 3 / 3 |
| Delayed event-a | 4 / 4 | 22 | AUV, 11 | 9 | 2 / 2 |
| Large uncertainty | 1 / 4 | — | unassigned | — | 2 / 2 |

In the loss control, the glider's event-b commitment is interrupted at minute 4. At minute 5 the USV interrupts event-c on its updated location, takes pending event-b, then resumes event-c. This deterministic ordering causes event-b to finish earlier than in the no-loss control, but event-c later; it does not establish that loss improves fleet performance in general. With event-a delayed, the AUV is free to take event-b and does not receive event-a until minute 12. The extreme error bound prevents all three events from being assigned. It is an artificial stress case, not an estimate of actual sensor uncertainty.

At the common horizon in the loss control the AUV has 296 J remaining (192 J propulsion, 12 J maneuvers), the USV 251.05 J (432.95 J propulsion, 16 J maneuvers), and the lost glider 291 J (5 J propulsion, 4 J maneuvers). The latter is energy at loss, not an operational reserve or a successful return. Each row reconciles initial energy with consumption; no energy accrues after loss. For workload balance, completed tasks are 2 AUV, 0 glider and 2 USV in the loss control, versus 2, 1 and 1 without loss. These are counts of distinct completed identities, not an estimate of fairness under realistic traffic.

The tests check timing against path length and speed, task and vehicle identity exclusivity, receipt-before-assignment, interrupted-task reassignment, fixed and delayed controls, contact geometry, return status, and energy reconciliation. They do not independently validate real vehicle motion, packet delivery, gateway handover protocols, estimation, moving-target prediction, multi-hop messages, energy depletion dynamics, docking, or fleet-scale performance. Continuous tracking, live native controller integration and comparisons with the annual workload remain open.

## Range-based localization control

A separate three-anchor control uses known planar anchor positions (0, 0), (10, 0), (0, 10) km. The scored true location is (4, 3) km. Three synthetic range measurements have fixed errors of +0.05, −0.08 and +0.04 km, each within a declared ±0.1 km bound. The estimator subtracts the squared circle equations to obtain a two-dimensional fix. It propagates the range bounds through those equations into coordinate intervals and reports a conservative enclosing radius; this is a deterministic bound, not a covariance or statistical confidence interval. There are no clocks, packet delay, depth, anchor error or multipath in this control.

The calculated position is (4.0785, 2.9928) km with radius 0.1759 km; the independently scored true error is 0.0788 km. At minute 4 the controller investigates only if a fix has been published and estimated distance to base plus radius is at most 5.5 km. A fix acquired and published at minute 3 permits investigation. With identical measurements but publication delayed to minute 6, the controller holds at minute 4. The test checks the bound at all 27 combinations of negative, zero and positive range error, and rejects malformed or physically invalid range inputs. These are geometric controls, not evidence that an operational estimator achieves this bound.

## Coordinated gateway rendezvous control

In a separate booked meeting, a collector leaves (0, 0) and a moving gateway leaves (8, 0). Both travel at 1 km/min to meet at (4, 0) during [4, 6), then return. A fixed west gateway at (0, 0) and the moving east gateway each have 3 km communication radius. The collector selects its nearest reachable gateway at each minute; a handover logs both positions and is checked against that radius. Transfer is allowed for each minute in the booked interval only while the collector and east gateway are within 0.01 km. This is a geometric service abstraction: it has no packets, propagation, authentication or gateway protocol.

The booking requires enough energy for each participant's complete planned outbound and return distance, a 4 J maneuver charge, and two transfer minutes at 2 J/min. Collector propulsion is 6 J/km and gateway propulsion 4 J/km. With 100 J each, both arrive at minute 4, transfer for two minutes, return by minute 10, and retain 44 J and 60 J respectively. The collector hands over from west to east at minute 3 and back at minute 8; both selections satisfy the physical range check. A gateway delayed by three minutes misses the booked interval and transfers zero minutes. At the common minute-10 horizon it has not yet returned: its remaining 76 J is not a completed-mission reserve. The collector still returns with 48 J. A 55 J collector or 39 J gateway refuses the booking, while exactly 56 J and 40 J are sufficient in the on-time case. The controls assume the booking is already shared and do not implement a negotiation protocol, independent failures or replanning.

The [coordination trace](results/coordination.json) retains both participants' positions at handover and transfer, individual energy totals, the rejected booking, and the early and delayed fixes. The two synthetic controls are separate from the fleet run above; they do not upgrade its geometric gateway events into network transmissions.

## Existing native navigation control

The existing native waypoint scenario offers a separate check of timing and uncertainty-aware decisions. We ran its full 60-second `Guarded` and `GuardedNoRanges` configurations at run 0 using the release libraries, without rebuilding. The existing waypoint checker reconstructs controller decisions and integrates recorded commands against truth. `Guarded` accepted four of four waypoints, none outside the 1.1 m true-position tolerance, and completed at 27.0 s. It made 43 range requests through completion and 94 over the full horizon. `GuardedNoRanges` accepted none and stayed at its initial position; its completion time is undefined. These results validate those native configurations only, not the synthetic VII fleet or its separate range estimator and rendezvous.

[Native vectors, scalar files, logs, runner record and environment](native/) are retained. The runner's `smoke.json` contains original temporary log paths; corresponding logs are retained under `native/0` and `native/1`. Environment metadata records release library hashes and a dirty-checkout flag. The file list from concurrent edits is omitted. Scalar and vector files have one final newline. The checker can be replayed against those saved vectors with NumPy installed:

```sh
python3 showcases/observatoryvii/missions/check_native.py audit/ocean/vii/missions/native
```

To regenerate, activate the repository environment and select the two existing full configurations with `research.py smoke`, then pass its output directory to `check_native.py`:

```sh
source setenv -q
python3 tests/maritime/research.py smoke /tmp/vii-native-new --full --timeout 120 \
  --match '^showcases/underwaterranging/waypoint-navigation.ini:(Guarded|GuardedNoRanges)$' --mode release
python3 showcases/observatoryvii/missions/check_native.py /tmp/vii-native-new
```

The smoke runner requires a fresh output directory and compatible prebuilt release libraries. The checker expects exactly these two configurations in the runner's recorded order. Matching a different set or order is invalid. The recorded library hashes identify the binaries used; no source-to-binary equivalence claim is made for unrelated local changes.
