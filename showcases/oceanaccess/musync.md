# How a reference reaches a second cluster

In `Cluster`, node 1 broadcasts time probes to nodes 2 and 3. Node 2
then serves as the reference for node 4. A reply is delayed by the child's
processing time, so halving the entire round trip would overestimate the
propagation time. The head fits the rate twice, following
[Chirdchoo, Soh and Chua, MU-Sync, §4.2](https://pws.npru.ac.th/nitthita/data/files/WUWNet2008.pdf).

1. Record send and return times on the reference clock and receive and
   reply times on the child's clock. Fit child arrival against reference
   transmission time to estimate the relative rate.
2. Divide the child turnaround by that rate. Subtract the result from the
   round trip before halving it. Add the resulting delay to the reference
   transmission time and fit again against the child arrival.
3. Broadcast each child's rate, offset and maximum absolute residual. The
   child corrects its INET `SettableClock` and adjusts frequency compensation.
   The maximum residual bounds errors in the retained fit observations.
   It gives no confidence interval for future motion or asymmetric paths.

The overlay uses a configured hierarchy, staggered replies and 28-byte
application frames over acoustic UDP. Simulation time drives the control
schedule. The timestamps come from the clocks. Five probes per round,
a 30 s refresh interval, a minimum of three usable exchanges, a 38 s
lifetime and residual rejection are ARDORA choices. An expired head
stops offering time. A clock step cancels an unfinished downstream fit
to avoid combining observations on opposite sides of a discontinuity.

From a configured root, run
`python3 showcases/oceanaccess/musync.py --mode release --output PATH` with
a fresh path. Repeat in debug mode. The checker reconstructs both root
regressions from transmitted and received frames, including microsecond
reference quantization. It checks update counts at every child and compares
the disciplined clocks with simulation time at 84 s. Stationary error was
at most 1 µs to displayed precision. With node 2 moving at 0.6 m/s the
largest observed error was 52 µs against a 100 µs limit. LostReference forces expiry and reacquisition, MissingReply
retains four exchanges, Sparse leaves two and RejectFit imposes a 1 ns
residual limit. The last two cases prevent node 3 from becoming ready.
This experiment assumes a shared message format and configured membership.
It does not establish protocol interoperability or automatic cluster election.
