# Receiver-local co-simulation observations

One coast station broadcasts. Two ships are under the same controller. One
ship decodes the report. Should both turn?

Check the observations for each vessel separately. Only the ship that
decoded the report can act on it.

In `ClosedLoop` the second ship’s radio rejects the signal as too weak.
`MaritimeCoSimulationCoordinator` can therefore pass an Automatic
Identification System (AIS) report to the controller for the first ship only.
At the next step the controller changes that ship’s motion. Follow the
receiver identity through the diagram.

```mermaid
sequenceDiagram
    participant S as Shore
    participant V as Vessel 1
    participant C as Coordinator
    participant P as Controller
    S->>V: AIS report
    V->>C: reportReceived
    C->>P: STEP with vessel state and report
    P->>C: MOTION
    C->>V: Install new segment and notify
```

`ClosedLoopKnownPayload` sends the configured Message 16 through the shore
MAC. The peer's REPORT includes the exact logical bits and receive timing.
`ClosedLoopBoundary` aligns the step with the first Message 4 delivery. The
delivery belongs to the following interval. When the aligned boundary is also
the final boundary, it occurs after the coordinator ends the run.

`ClosedLoopOperational` adds a moving source. A received source position
causes the first vessel to turn south. The completed measurement file matches
its first later position admission to a shore delivery, whose speed, course
and position are checked against the new segment. The shore delivery is not a
controller observation because shore is not a controlled receiver.

The operational test uses seed 23. Vessel 1 receives the source report at
60.957712 s and turns at the 61 s barrier. Its first position report after
the turn starts at 61.306667 s. At 2 m/s south, the predicted position
is 0.613 m from the barrier and 0.686 m from where continuing east would
have put it. Both distances exceed twice the 0.3 m position tolerance, so
neither stale position could pass the check.

`ClosedLoopBandPolicy` sends a regional channel command and a later position
on the regional band. The peer receives the physical frequency. A separate
frequency-only fallback report appears in the measurement file and is omitted
from the peer stream.

The motion-only periodic fixture sends a valid first batch followed by a
second batch with a wrong tick, duplicate vessel ID, or overspeed command.
Each run reports the coordinator's rejection and retains one mobility
notification per vessel at the first barrier and zero at the rejected
barrier. The coordinator validates every command before installing any
segment. A closed-loop fixture also points one vessel's reporting module
at a second anchored coordinate system with the same parameters. The
coordinator rejects the mismatch, and a listening socket confirms that no
connection was made. The same fixture completes when the coordinator and
both reporting modules use the alternate coordinate system.

Run the integration cases with the [debug build](../../README.md#add-a-debug-build)
and the ARDORA environment loaded.

```sh
INET_AIS_COSIM_INTEGRATION=1 python3 -m unittest discover -s examples/aiscosimulation -p test_cosimulation.py
```

The tests cover the specified local geometry, deterministic seed and
fixed-step controller. They do not model detailed ship dynamics.
