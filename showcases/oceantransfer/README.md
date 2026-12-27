# Which bytes still need to cross the water?

The logger has segments 0 and 1 when the vehicle leaves the optical link.
In **Handover** the vehicle has already received a bitmap, so only 2 and 3
cross the acoustic link. In **LostProgress** it has heard nothing. After a
four-second timeout it repeats segment 1 acoustically to ask what arrived.
The logger confirms 0 and 1, then receives the tail once. Check both the
logger's receipt and the vehicle's confirmation. **NoRetries** shows why
they differ after the final reply is lost.

## Reproduce the trials

From an ARDORA build with [matching INET](../../COMPATIBILITY.md), run

```bash
source ./setenv
out=$(mktemp -d)
python3 showcases/oceantransfer/check.py "$out/core"
python3 showcases/oceantransfer/compare.py "$out/comparison"
python3 showcases/oceantransfer/dock.py "$out/dock"
MODE=release tests/run-test tests/module/OceanTransfer_1.test
```

Add `--mode debug` to any Python command for debug libraries. Each driver
requires a new directory and keeps the simulator logs, vectors, scalars and
`results.json`. The [native fixture](../../tests/module/OceanTransfer_1.test)
compares all 600 bytes, scripts unexpected metadata and corrupt payloads,
repeats final segments and fills the receiver’s three test slots. A second
peer tests stale metadata, out-of-range bits and a full bitmap without a
verified completion. The fixture also runs with `MODE=debug`.

The two optional CoAP trials need a separate [Block2 revision](../../integrations/miot/block2-revision)
of MIoT. Its client exposes the delivered bytes. The [SenML revision](../../integrations/miot/revision)
for the [acoustic service suite](../maritimeiot/README.md) provides the codec
on a different branch. Each of these revisions lacks the other feature.
Keep separate builds against the same INET and OMNeT++ installation.
With release and debug libraries available for both ARDORA and INET,
run the following from the ARDORA root. For a release-only build,
replace `release debug` with `release` and omit the final comparison.

```bash
(
    set -e
    export MIOT_ROOT="$out/miot-block2"
    git clone --no-checkout https://github.com/mgonzalezlopezudc/MIoT.git "$MIOT_ROOT"
    git -C "$MIOT_ROOT" checkout --detach "$(cat integrations/miot/block2-revision)"
    for mode in release debug; do
        make -C "$MIOT_ROOT" -j3 MODE="$mode" INET_ROOT="$INET_ROOT"
        python3 showcases/oceantransfer/compare.py "$out/with-coap-$mode" --mode "$mode" --miot
    done
    cmp "$out/with-coap-release/results.json" "$out/with-coap-debug/results.json"
)
```

Each mode runs seven UDP controls and two Block2 trials. Only the two
Block2 runs load MIoT. The subshell restores any previous
`MIOT_ROOT` when it exits. With an existing build of this revision, set
`MIOT_ROOT` to its absolute path for the comparison command alone.

The runs use number 0, seed set 0, no warm-up and nanosecond resolution.
The tables describe deterministic simulation controls on ARDORA changes
from `a10da33c`, INET `d32fbda9` and OMNeT++ 6.5.0. All positions, power
levels, thresholds, traces and protocol timers are synthetic test choices.
No measured device or field reliability is implied.

## Read the transfer timeline

[Transfer](omnetpp.ini) starts at 1 s, with a 150 m path, sound speed
1,500 m/s and half-duplex modems at 10 kbit/s. A full record has 23
observation, 24 object and 170 data bytes. Add IPv4/UDP (28 B), MAC
(23 B), a 96-bit physical header and 100 ms preamble. The result is
324 ms, or 260 ms for the 90-byte tail.

| Event | Absolute simulation time |
|---|---|
| First bit leaves the vehicle | 1, 1.4, 1.8, 2.2 s |
| Last bit reaches the logger | 1.424, 1.824, 2.224, 2.560 s |
| Logger transmits after 1.5 s of silence | 4.060 s |
| Vehicle receives 33-byte feedback | 4.3368 s |
| Timeout without feedback | 5 s |

```mermaid
sequenceDiagram
    participant V as Vehicle
    participant L as Logger
    V->>L: Four segments starting at 1 s
    Note over L: Complete at 2.560 s
    L->>V: Progress at 4.060 s
    Note over V: Confirmed at 4.3368 s
    Note over V: Without feedback the timer fires at 5 s
```

The idle interval exceeds the largest gap between surviving frames in a
four-frame burst. Changing the rate, spacing or path requires checking both
the idle interval and the round-trip timeout again. A completely lost burst
elicits no reply. **MissingBurst** repeats 3, then sends 0, 1 and 2.
**MissingLast** gets a progress reply at 3.724 s even though the last
segment never entered the assembly. These loss switches discard packets
at application ingress, retaining their airtime. **ExactExpiry** rejects a
tail arriving exactly at its deadline. **LateSuccess** expires the sender
at the exact feedback arrival time. Each run stops at 20 s.

The [sender and receiver](../../src/ardora/applications/oceantransfer/OceanTransfer.cc)
reuse [bulk framing](../../src/ardora/applications/maritime/MarineBulkObservation.h)
and one common generation timestamp. Every attempt gets another record
sequence. The sender allocates a fresh object ID at each application start.
The receiver retains up to four entries, including payloads, until expiry.
A restart cancels pending replies and retains unexpired entries. Conflicting
metadata or bytes abort an incomplete assembly. A bad CRC also leaves a
failed entry. Only a matching retry of a verified entry can repeat success.
The checker compares each successful delivery with the 600 original bytes.

**ReceiverRestart** shuts down the logger application at 3 s, after
verification and before the reply. It returns at 4 s. The repeated tail
elicits one success and no second delivery. **SenderCrash** stops the
sender application at 1.6 s. The first progress reply reaches a closed UDP
port at 3.6008 s, adding a 79-byte ICMP error frame to the airtime. After
startup at 4.5 s, the new object delivers once. The incomplete first
generation expires at 19 s.

The local feedback format on UDP 5002 has a version byte (1), state byte
(0 progress, 1 verified, 2 failed), source ID (4 B), object ID (8 B),
creation nanoseconds (8 B), byte length (4 B), CRC-32/ISO-HDLC (4 B),
segment count (2 B), then the bitmap. Integers are big endian. Segment
zero uses the low bit of the first bitmap byte. Unused bits must be zero.
Progress merges by union within the generation. The restart comparison
deliberately clears local progress on a bearer change. Data uses port 5000
and probe echoes use 5001. This profile assumes trusted peers, a shared
time base and one transfer at a time on the modem.

## Recover after a blackout

Run `MODE=release tests/run-test tests/module/OceanTransferBlackout.test`
from an activated checkout. The surveyor sends indices 0 and 1 optically,
then leaves the beam. Optical and induction probes go unanswered. Both
acoustic segments are transmitted, but the logger's acoustic sensitivity
is deliberately too high for reception. The surveyor returns to optical
range by 8 s.

| Maximum age from creation at 1 s | Logger outcome |
|---|---|
| 6 s | Both ends expire the partial object at 7 s. No later retry delivers it. |
| 18 s | The retry sends index 3 first, learns that 2 is missing and supplies it. The logger delivers the 600 bytes once at 12.836024484 s. |

A repeated progress bitmap with no new segments leaves the sender's
feedback timer running. A verified completion still ends the transfer
when its bitmap equals the previous progress report. The
[scripted peer](../../tests/module/OceanTransfer_1.test) tests both
cases in one generation.

## Compare the bearers

[The turn](turn.trace) uses seconds and local x, y, z metres, positive
upward. Both endpoints stay at z = −5 m. From 3 to 5 s the vehicle moves
from (0, 0) to (9, 1), with the logger at (10, 0). The final position is
outside the optical cone and below the optical model's minimum range.
Probe decisions use only timely echoes. There is no steering or alignment
controller. Each mobile trial budgets 20 W for two seconds of propulsion
(40 J), separately from radio airtime. All other propulsion power is zero.

| Trial | Sent indices | Probe requests / echoes | Receipt at logger (s) | Total airtime (s) |
|---|---|---|---:|---:|
| Handover | 0 1 2 3 | 3 / 1 | 5.790087 | 0.773432 |
| LostProgress | 0 1 1 2 3 | 5 / 1 | 9.914765 | 1.280480 |
| Restart | 0 1 0 1 2 3 | 5 / 1 | 10.417773 | 1.604480 |
| AcousticOnly | 0 1 2 3 | 0 / 0 | 6.274385 | 1.585600 |
| Induction | 0 1 2 3 | 3 / 2 | 5.536504 | 0.064392 |

**LateOptical** delays motion until 6.6 s so the repeated segment 1
reaches the logger optically. **Interrupted** expires before the next
offer. The checker matches MAC sizes and radio state intervals in both
directions against each bearer MTU and medium duration limit. A full
induction frame needs 22.4 ms, within the selected 30 ms limit. The
optical limit is 3 ms for the 2.24 ms frame. The first optical round
trip from probe to selection takes 1.136088 ms. Optical and induction
timeouts consume 5 ms and 20 ms when both preferred links fail.

## Compare repair, parity and Block2 separately

[comparison.ini](comparison.ini) uses the same fixed acoustic distance,
rate, framing and object, with raw packet bytes, computed checksums and
scheduled acoustic noise. Each loss trial masks the second data frame
of its protocol. Noise times differ with request timing. These comparisons
hold the erased block ordinal fixed. All totals include reverse traffic.

| Trial | Sensor / sink frames | Receipt (s) | Airtime (s) |
|---|---|---:|---:|
| Selective | 4 / 1 | 2.5600 | 1.4088 |
| SelectiveLoss | 5 / 2 | 5.2608 | 1.9096 |
| Parity | 5 / 0 | 2.5600 | 1.5560 |
| EraseOne or EraseTail | 5 / 0 | 3.0240 | 1.5560 |
| EraseTwo | 5 / 0 | incomplete | 1.5560 |
| Unprotected | 4 / 0 | incomplete | 1.2320 |
| Block2 | 5 / 5 | 4.1688 | 2.1688 |
| Block2Loss | 6 / 6 | 6.553182 | 2.6088 |

[OceanParity](../../src/ardora/applications/oceantransfer/OceanParity.cc)
uses a local version 2 object header. Indices 0 through 3 carry the
original data. Index 4 carries their bytewise XOR with zero extension
of the tail to 170 bytes. The receiver can recover one erased block by
XORing the surviving blocks with parity, trimming the tail and checking
the object CRC. It keeps five bounded slots for one source (42), ignores
older generations and sends no delivery report. The sender always pays
for parity even on a clean path.

MIoT performs confirmable GETs on `/object`. [RFC 7959 sections 2.1–2.4](https://datatracker.ietf.org/doc/html/rfc7959#section-2.1)
define Block2 option 23 and its block number, more flag and size exponent.
Here the preferred exponent is 3 for 128 bytes, giving four full response
payloads and an 88-byte tail. The loss trial checks a client retry, server
duplicate and a single completed request. The checker compares the complete
delivered byte stream for both MIoT and parity. It measures this specific
download and does not qualify general CoAP interoperability.

## Wake the main receiver

[Wake](power.ini) sends a one-byte address at 1 s. The separate low-power
radio finishes decoding at 1.204 s after 104 ms on air and 100 ms of
propagation. Address 42 starts a 50 ms transition. The main receiver needs
the full 100 ms preamble. Starting its arrival at 1.253999999 s misses
the packet. At 1.254000001 s it delivers one. A wrong address leaves the
main receiver asleep. **MissedCall** lowers the call power below sensitivity.
**FalseWake** sends the right address without subsequent data. These are
controlled failures, independent of stochastic false-alarm probabilities.

Integrating both INET state-based electrical loads through 2 s gives
0.0376 J for the modem plus 0.002404 J for the detector in **Wake**.
**Scheduled** uses the same 400 ms window without a detector and costs
0.0376 J. The call stays on air in both runs. The checker includes the
final sleep interval after the last state change and reports radiated
energy separately. Neither electrical total includes the transmitting node.

## When does the load restart?

[Harvest](harvest.ini) connects a trace-driven electrical generator and a
single switchable load to INET SimpleEpEnergyStorage. The 5 J initial
charge reaches the 6 J cap at 1 s and spills 2 J by 3 s. The 1 W load
switches off at 8 s with 1 J remaining. Restoring 2 W at 9 s raises
storage to 3 J at 10 s and switches the load back on. At 11 s, 5 J
initial plus 10 J harvested minus 9 J consumed and 2 J spilled leaves
4 J. **NoHarvest** switches off at 4 s and stays at 1 J. These thresholds
control the dedicated load only. The store assumes zero off-state load,
no other consumers and no conversion loss.


## How much berth time buys a survey?

[Docking trials](dock.ini) reuse the [adaptive docking vehicle](../maritimecooperation/ADAPTIVE-RELIABLE-DOCK.md).
The vehicle starts with 30 J. The survey requires 55 J, so the vehicle
requests a berth, follows the approach waypoints and waits for acoustic
confirmation before drawing 8 W. It then clears the berth and checks
the remaining route. Travelling 33 m at 2 m/s takes 16.5 s. Planning for
2 W of propulsion, 0.2 W of hotel load, 0.15 W of radio demand and an
8 J return reserve requires 46.775 J at clearance.

| Trial | Charge limit | Available minus required | Return time | Energy at return | Energy at 40 s |
|---|---:|---:|---:|---:|---:|
| DockShort | 4.85 s | −0.061 J | refused | — | 40.424 J |
| DockLong | 4.86 s | +0.016 J | 31.715 s | 9.575 J | 7.504 J |
| DockFull | 5 s | +0.847 J | 31.822 s | 10.406 J | 8.361 J |
| DockDirect | no berth | +14.875 J | 20.500 s | 24.875 J | 20.000 J |

An extra 10 ms changes admission in this synthetic case. With a 5 s
limit the controller stops after 4.967 s when its estimated deficit has
been covered. DockDirect starts with 70 J and makes its decision at the
origin. The [checker](dock.py) compares the acoustic exchange, charge
interval and vehicle states with the battery trace. It integrates demand
and generation through 40 s. DockLong returns above reserve, then draws
0.25 W while idle and falls below 8 J by the horizon. The 8 J requirement
applies at return. This experiment assumes ideal waypoint tracking and
constant charging power. It does not model capture mechanics, contact
loss or charger efficiency.
