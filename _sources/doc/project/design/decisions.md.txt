# Design decisions and their limits

Changing the channel model, the receiver or the controller can
change a survey result. Which part can you replace while keeping
the rest of the comparison intact? Three design decisions determine
where ARDORA draws those boundaries.

## Why build a separate library?

ARDORA links a separately built INET. This keeps the upstream framework
usable without maintaining a private patch series. It also makes the INET
revision and enabled features part of the experimental conditions. Test
the intended build pair when moving the pin. A fork-specific correction
can disappear even when the new build succeeds.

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
