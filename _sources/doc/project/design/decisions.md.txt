# Design decisions and their limits

![The channel determines what reaches the receiver. Its decision controls what information the controller can use.](../../src/chapter-art/photorealistic/where-models-meet.svg)

Suppose you swap the channel model and every packet still gets through.
Then you look at received power. In the mobile replay example, one model
predicts nearly thirteen times the gain of the other.

To pin that difference on the channel, you need to keep the motion, radios
and workload fixed. Three design decisions determine what you can replace
independently in ARDORA.

## Why build a separate library?

ARDORA links against a separate build of INET. You can use the upstream
framework directly. Record its revision and enabled features with each
experiment. When changing the supported INET revision, test it with ARDORA. A
successful build alone will miss a change of behaviour that used to depend on
a patch in the maritime fork.

NED uses `ardora` to separate model names. Retaining the existing C++
namespace preserves registration and source compatibility. Loading the
old maritime fork alongside ARDORA would register duplicate classes.

## Packet-level reception

A receiver evaluates a packet using a declared statistic over a specified
window. This allows many stations to share one simulated channel without
synthesizing each waveform. A waveform-derived table remains tied to its
frame, modulation, bandwidth and statistic. Verify that a repeated query
for the same packet does not draw a second random outcome.

The acoustic model maps squared pressure to equivalent power so it can
use INET's spectral arithmetic. A common factor cancels in a power ratio
but changes absolute thresholds. Check both quantities against the
[reference calculation](../rule/scientific-modelling.md). Use a separate
electrical model to estimate battery drain.

## Who can know an outcome?

The [gateway](architecture.md) records local confirmations while the sink
counts unique records. This keeps a failed onward hop visible. Collapsing
the two counters would hide a wrong destination port.

The same principle applies to [autonomous control](../domain/autonomy-and-energy.md).
An evaluator may inspect true state. A controller needs an explicit sensor
or message path unless the experiment declares perfect information.
Changing that assumption changes the question the run can answer.
