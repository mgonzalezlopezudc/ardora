# Class B carrier-sense reports

C6 adds carrier-sense scheduling. The reporting fixture checks that the
first Message 18 follows the one-minute initialization period and carries
the fixed communication state. In the control, each Message 24 pair uses
one channel, Part B follows Part A within one minute, and the next pair
uses the other channel. A second run starts a Message 20 burst one slot
after the first Part A and reserves subsequent slots through its Part B
deadline. The fixture verifies that the ship decodes the reservation on
the Part A channel, skips the blocked Part B, and sends the next complete
pair on that same channel. The control checks the nominal 180 s position
cadence at rest. A third run uses an 8 m/s vessel and checks the nominal
15 s cadence.

The synchronization fixture starts the vessel on a displaced internal
clock. An Annex 2 transmission gives it a new phase, which it still uses
for the first Message 18 about 25 seconds later. The second Message 18
uses the internal phase after the source expires. A decoded Class B CS
peer transmission shifts the third Message 18, and the fourth returns to
the internal phase. The fixture compares transmit timing after removing
the 20-bit RF start offset. A second run compares the first two ship
transmissions with the rolling 60-second mean from seven scripted source
identities. The allowed jitter is three bit periods. Four earlier samples
expire between comparisons.

## Scheduled and unscheduled access

The [sensing fixture](M13716AisClassBCsSensing.test) sends short energy
bursts that end before the carrier-sense decision. Every scenario runs
with the threshold and GMSK reception models, in that order. The ship
transmits on AIS 1 and a separate station monitors the channel.

| Runs | Trigger and interference | Observation |
|---|---|---|
| 0–1 | All ten candidates for the first scheduled position are busy | The next scheduled position reaches the monitor. |
| 2–3 | Dimensions change at 132 s on an idle channel | One Message 24B reaches the monitor with the new dimensions. |
| 4–5 | The same update with energy in the first 45 slots (1.2 s) | At least one candidate is busy. The ship transmits once after interference ends. |
| 6–7 | Energy in 375 consecutive slots (10 s) | The ship senses ten busy candidates. Neither station records a Message 24 transmission or reception through 175 s. |

M.1371-6 A7-3.22 calls for a Part B update when vessel dimensions
change. This gives the test a request outside the six-minute static
cycle. Every update run first requires a position report at the monitor.
For successful updates the test checks the source, changed dimensions,
frequency, arrival time and RF start at bit 20. It requires the actual
transmission within 25 s in these seed-0 scenarios. A6-4.3.3.2 applies
that limit to the nominal transmission time, which the probe cannot
observe directly. These runs do not establish the response timing for
a Message 15 interrogation.

The threshold fixture raises the background power on one band. The older
minimum ages out while the other band still rejects the same power. A
stronger interferer tests the upper threshold clamp.

[Class B CS reports](M13716AisClassBCsReports.test) · [Synchronization](M13716AisClassBCsSynchronization.test) · [Carrier sensing](M13716AisClassBCsSensing.test) · [Threshold](M13716AisClassBCsThreshold.test)
