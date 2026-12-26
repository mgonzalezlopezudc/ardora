# Maritime review checks

![Shortening a timer can add a transmission without changing the count of distinct readings. Restore the old delay to test this explanation.](../../src/chapter-art/photorealistic/a-control-for-the-timer.svg)

The new run delivers exactly as many readings as the old one. The relay
transmits twice as often. If you stop at the sink counter, you’ll approve a
change without ever finding out where the extra packets went.

Restore the old timer while holding geometry and workload fixed. Look for
cancellations at the relay and duplicate copies at the destination.

For each change that might explain the result, run a comparison in which only
that change is reversed. Write down what should change and what should stay
the same before you run it. The table gives one example for each part of the
network.

| Area | Question | Discriminating control |
|---|---|---|
| AIS and VDES | Does a shared radio transmit the expected reports while serving a transfer? | Vary the competing request and count reports per ship separately from transfer completions. |
| Acoustic reception | Which signals overlap at the receiver? | Change propagation delay so the later departure arrives first. Compare with a zero-gain interferer. |
| Optical links | Can a geometrically nearby peer receive outside the beam? | Hold range fixed and rotate the endpoint across the configured field of view. |
| Coordinates and mobility | Do depth, altitude and local axes agree at initialization? | Use a known submerged waypoint and inspect the first notification and final stop. |
| Delay-tolerant networking | Can a queued copy outlive the useful observation? | Move contact opening across expiry and inspect every retained copy and destination receipt. |
| Gateways | Which service acknowledges a record? | Keep the terrestrial handoff and remove the final listener. Count unique receipts. |
| Energy and autonomy | Can the controller act on information it has yet to receive? | Delay a bid or a position update and inspect the decision before and after arrival. Compare energy at a common end time. |

## Separate truth from observations

A vehicle can use a position estimate to declare arrival while an evaluator
uses the simulator’s true position to score the error. Keep these paths
separate. Trace each controller input to its timestamp and source. If an
experiment intentionally supplies perfect information, label that assumption
and include a delayed or noisy comparison before drawing conclusions about
sensing performance.

These are review prompts. Record which controls were actually exercised
and any untested boundaries in the evidence for the change.
