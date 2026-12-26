# Maritime contact and backhaul study

The ship can see a satellite. The satellite can’t yet reach the ground
station. Follow one message across two spacecraft and time the wait. Then
compare it with the delay when two coastal messages compete for the same
radio resource.

The supplied scenario delivers all five packets. The AIS and ASM messages
share a coastal resource, with AIS sent first. A third message waits onboard
two satellites for its next contact. Wi-Fi and cellular carry the remaining
two observations over separate backhaul resources.

```text
                       [Satellite 0] ── inter-satellite ── [Satellite 1]
                      /                                        │
  [Vessel] ── VDE-SAT                                         │ ground contact
      │                                                       [Ground]
      ├── VHF ──────────────────────────────────────────────────┤
      ├── Wi-Fi ── [Access point] ──────────────────────────────┤
      └── Cellular ── [Base station] ───────────────────────────┤
                                                              [Shore]
```

Run the study from this directory.

```sh
python3 network_study.py network-study.json --output /tmp/maritime-network.json
python3 -m unittest -v test_network_study
```

The example is deterministic. Follow one message from queue admission through
route selection and transfer to receipt. Also check for expiry and queue
overflow. Expect the AIS position report at 1 s and the application-specific message
(ASM) at 2 s. The Wi-Fi and cellular messages should both arrive at 5 s. Look
for the satellite observation at 7 s.

The satellite observation takes four links. Close the satellite-to-ground
window and the reading stays at satellite 1 until the run ends. Separately,
add 200 dB of terrain loss to the VHF path. Both coastal messages then miss
their deadlines.

Each satellite follows the circular spherical-Earth trajectory used by
`generate_leo_pass.py`. Every second the model evaluates contact windows,
elevation, Earth occlusion on inter-satellite links and a free-space power
budget. Antenna gain, sensitivity, terrain loss and a sea-reflection gain are
explicit scenario inputs. The example uses co-located ground nodes and
illustrative values. It cannot predict an operational link or coverage.

Links carry whole packets in one-second slots. A configured resource can
represent a beam, a shared radio or a backhaul channel. Links sharing a beam
compete for its capacity. Increasing that capacity models additional parallel
resources with ideal isolation. Different resources can transmit at the same
time. Give links a common resource to represent shared equipment.
Finite packet queues, per-packet deadlines and
priority ordering expose congestion. At the start of each slot, packets
at their deadline expire and release their queue positions before arrivals
compete for admission. This model does not resolve a waveform,
radio acquisition or standards-defined
AIS, ASM, VDES, Wi-Fi or cellular scheduling.

An optional beam identifies a ground centre, angular half-width at the
satellite, channel and interference radius on the Earth. A ground endpoint
must fall within the cone from satellite to centre. Two simultaneous beam
transfers on the same channel collide when the angular separation of their
ground centres is within either beam's interference radius. Both packets
remain queued and may retry. This is a geometric threshold model with no
antenna sidelobes, capture or interference power calculation.

An optional `routes` list supplies alternatives for each message. At its
creation time, the model forecasts the earliest contact on each route and
selects the earliest predicted arrival. The forecast ignores queues and
competing traffic. A blocked VHF link therefore sends a test packet through
Wi-Fi, but the result is a sensitivity experiment and carries no guarantee
of real handover performance. Fixed `route` values provide controls.

## Constellation population experiment

`python3 fleet_study.py --satellites 2 4 --stations 1 2` builds four
scenario inputs from circular trajectories and candidate routes, then prints
the number of packets and individual delays. Four equatorial vessels are
positioned at longitudes 0, 10, 25 and 85 degrees. Each offers three
observations with staggered starts. Ground stations are at 0 and 85 degrees.
With the default 240 s horizon, two satellites deliver 9/12 observations
with either station count. Four satellites deliver 9/12 with one station and
12/12 with two stations. The supplied geometry and three-minute observation
period are designed to expose a coverage difference. They cannot establish
global coverage, and the backhaul is a simplified link budget.
