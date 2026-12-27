# Object transfer, wake-up and docking evidence

The [ocean transfer trials](../../showcases/oceantransfer/README.md)
demonstrate recovery for the specified deterministic losses. They give no
field estimate of packet loss, charging efficiency or mission reliability.
The review covers the working tree over ARDORA `a10da33c`, including new
files, with INET `d32fbda9` and OMNeT++ 6.5.0. The [requirements](../../plan/pending/maritime-u17-u30.md)
define U22, U25 and U28. The docking comparison starts U38.

## Findings and checks

* **U22 and U28 delivery.** The original Python checks accepted any 600-byte
  object after selective repair or a bearer change. Only the native handover
  callback compared content. The [receiver](../../src/ardora/applications/oceantransfer/OceanTransfer.cc)
  now exposes optional octets after successful CRC verification. Both
  [transfer](../../showcases/oceantransfer/check.py) and [comparison](../../showcases/oceantransfer/compare.py)
  check every delivered byte. Altering the first octet in a copy of the
  Induction results failed the comparison. Removing the reverse induction
  frame and its radio trace also failed. Feedback must use the same bearer
  as the burst it acknowledges in these runs.
* **U28 probe.** A token with a bit error but intact sequence number could
  select a bearer if it reached the callback. [UnderwaterProbeApp](../../src/ardora/applications/underwater/UnderwaterProbeApp.h)
  now ignores it, including in the standalone application. The
  [native fixture](../../tests/module/OceanTransfer_1.test) injects a damaged
  token and a clean one at the callback, bypassing UDP rejection. Only
  the clean one may cancel the deadline. The fixture also exercises
  conflict, corruption, saturation and stale or unverified replies.
* **Lifecycle.** ReceiverRestart preserves verified state while cancelling
  pending feedback. SenderCrash interrupts a paced burst and starts a fresh
  generation. A verbose rerun identified the unexpected frame at 3.6008 s
  as ICMP type 3 code 3. The sender application had crashed while UDP
  remained operational. The 79 bytes contribute to airtime. The earlier
  generation expires incomplete while the new one succeeds. These are
  application operations on surviving hosts. Persistence through module
  destruction or a simulated disk failure remains untested.
* **U25 power.** The original radiated energy calculation used literal
  durations and powers. It now checks the two transmission state traces
  and effective watt values. The separate electrical calculation integrates
  the detector and main receiver through 2 s. Wake consumes 0.040004 J,
  Scheduled 0.0376 J. Their common receive window gives the detector no
  opportunity to save listening time. INET storage schedules the 6 J
  crossing at 1 s. The controller measures 2 J spill by 3 s, shuts down
  at 8 s and restarts at 10 s. This dedicated load has no radio coupling.
* **U38 admission.** The [four docking controls](../../showcases/oceantransfer/dock.ini)
  use the existing acoustic berth protocol, waypoint mobility and energy
  store. Initial trials with 5 s and 6 s limits both selected 4.967 s.
  Exploring the decision boundary then gave refusal at 4.85 s and return
  above reserve at 4.86 s. The [checker](../../showcases/oceantransfer/dock.py)
  verifies the exchange and compares integrated generation and demand
  against each recorded battery level. These limits were selected after
  observing the trajectory. The result is a regression case for this
  controller, with no claim about physical docking tolerance.

## Reproduction and compatibility

Use the [commands and profiles](../../showcases/oceantransfer/README.md#reproduce-the-trials).
The native fixture, 26 transfer and power runs, nine comparison runs
including Block2, and four docking cases passed in release and debug.
The transfer, comparison and docking JSON summaries matched across
modes. Each configuration uses run 0 and seed set 0. The two build modes
exercise one deterministic input.

The [SenML pin](../../integrations/miot/revision) lacks the delivered byte
vector and the [Block2 pin](../../integrations/miot/block2-revision) lacks
the SenML codec. Replacing the first with the second would drop binary
sensor coverage. The 20 acoustic service checks passed in release with
the SenML checkout at `8c51977`.

For Block2, the first comparison used an existing MIoT build. A clean
clone then checked out `f5efebb521208d8c6320edd755bc03815468dfda`
with detached HEAD and a clean working tree. Release and debug builds
used three parallel jobs against INET `d32fbda9`. All nine comparisons
passed in each mode. The simulator logs confirmed the isolated MIoT
source path for both Block2 trials. The MIoT, INET and ARDORA library
hashes stayed constant within each run set. Both JSON summaries matched
the original comparison byte for byte. The clean transfer delivered the
object at simulation time 4.1688 s. Loss of the second response delayed
delivery until 6.553181708 s with one retry. Both delivered all 600
bytes once.

The simulator warns about inherited initial X in the trace-based survey
and unused detector settings when the scheduled profile omits the
detector and its controller. Those profiles use explicit trace files or
a timer-controlled receiver respectively.
