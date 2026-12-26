# Did the upload finish before the vehicle submerged?

In `Gap`, the vehicle sends one observation at 2 s and loses the link at
2.05 s. The observation reaches the sink at **2.100888 s**. The first
evidence of reception arrives back at the vehicle at **8.100464 s**.
An application that sends a second copy after a second of silence would
spend airtime on a record the receiver already has.

From the ARDORA root, build the release pair and run

```bash
source ./setenv
make -j2 MODE=release
python3 tests/maritime/harbour_services.py
python3 showcases/maritimeltp/check.py --mode release
MODE=release tests/run-test tests/unit/LtpSegment_1.test
cd showcases/maritimeltp
ardora --release -u Qtenv -c Gap -r 0
```

Look at the first packet inside `sensor.app[0]`. The local endpoint
submits a one-byte record to the Bundle Protocol version 7 agent (BPv7).
The agent stores the 59-byte serialized bundle. At contact opening the
Licklider Transmission Protocol (LTP) adapter sends it as one reliable
block. The final data segment asks for a reception report. The recipient
can hand the block to its BPv7 agent immediately. Its report has to wait.

## Change only the contact information

[The channel script](gap.xml) disables new transmissions in both
directions from 2.05 to 8 s. The data packet has already left the
transmitter. The same 1 Mbit/s wired control and 100 ms propagation
delay apply in these runs. Of this pair, only `Gap` tells the LTP engines about the
outage. Its sender pauses the checkpoint timer for 5.95 s. Its receiver
holds the report until the next opportunity.

| Run | Application delivery (s) | What happened to feedback? |
|---|---:|---|
| Clear | 2.100888 | The report reached the sender at 2.201352 s. |
| Gap | 2.100888 | One report after contact resumed. No data retry. |
| UnannouncedGap | 2.100888 | Both engines exhausted the two retries. The sender submitted 118 repeated bundle bytes during the closure. |
| ReportLoss | 2.100888 | A repeated checkpoint triggers the report at the sink. Confirmation at 3.201352 s precedes the sink’s 5 s retry timer. |
| ClosedStart | 8.100888 | The 3 s contact request waits for reopening. No checkpoint timer has started. |
| ExpireInGap | None | The bundle expires while waiting. The sender makes zero attempts. |
| InFlight | 2.100888 | The link closes at 2.15 s. The report is already travelling. The sender confirms at 2.201352 s with zero pause, but its acknowledgement cannot leave. |
| AckLoss | 2.100888 | Losing the first report acknowledgement repeated the report only. |
| Expired | None | A 500 ms lifetime elapsed before the 2 s opportunity. |
| Udp and UdpGap | 2.100752 | UDP sent the block once. There is no transport receipt. |
| Tcp and TcpGap | 2.705240 and 9.705240 | TCPCLv4 had to establish a session. The outage interrupted establishment. |

The checker also runs `Clear` with a planned gap starting at 2.5 s.
The complete report arrives before that gap. The timer must record
zero suspended seconds even though its original deadline falls inside
the planned closure.

The endpoint rejects duplicate delivery or a different payload. Compare
`ltpConfirmed` separately at each end. At the sender it denotes a complete
reception claim. At the receiver it denotes the report acknowledgement.
`ltpWireBytes` counts LTP bytes handed to UDP, including packets submitted
when the channel is disabled. Neither counter proves application delivery.
Use `deliveredAtNs` at the consuming endpoint for that.

## Which bytes have to travel twice?

Compare `Segmented` and `Repair`. Both split a 59-byte block into segments
of 16, 16, 16 and 11 bytes. The last carries a checkpoint, a request to
report which bytes arrived. In `Repair` a [channel disturbance](one-loss.xml)
corrupts the second frame. The first report claims bytes 0–15 and 32–58.
The vehicle acknowledges that report and repeats **only bytes 16–31**.
This repair carries a new checkpoint and identifies the report that
triggered it. The next report covers bytes 0–31. The sender remembers
the earlier claim for 32–58, so the two reports together confirm the block.

[The checker](check.py) prints a temporary directory. Inspect
`Repair/sensor.pcap` there to follow the nine frames. The checker reads
the PPP captures independently, decodes the UDP payloads and checks
directions, session and serial numbers, report bounds, actual repair
bytes and application results. These are run 0 results on the wired link.

| Run | Application delivery (s) | What to check |
|---|---:|---|
| Segmented | 2.101992 | Four data frames, one report, one acknowledgement. |
| Repair | 2.303432 | The extra exchange costs 16 repeated bundle bytes. |
| OutstandingReports | 2.303048 | The repair leaves immediately because the sender suppresses the first acknowledgement. The original report still needs a reply. |
| ConcurrentRepair | 2.304904 | Two 87-byte bundles carry two coded symbols. One session repairs bytes 16–31 and 48–63 while the other completes. Both symbols reconstruct the 47-byte message. |
| Reordered | 2.140992 | The missing frame arrives late. The receiver delivers once and still answers the repair checkpoint. |
| ThreeOutages | 3.101992 | The data, report and acknowledgement each wait for a different opening at 3, 5 and 7 s. |
| BriefOutage | 2.101992 | A 60 ms pause ends before the nominal reply. The deadline stays unchanged. |
| CancelRepair | None | A zero repair budget causes a sender cancellation with reason 5. |
| CancelRetry | None | Losing the first cancellation acknowledgement causes exactly one cancellation retry. |
| CancelReport | 2.101992 | The sender has a complete claim. The receiver cancels with reason 2 after losing the report acknowledgement and exhausting its retry budget. |

A scripted UDP peer sends a full claim while the sender is waiting
for its first contact. The sender ignores the claim because it has yet
to transmit a checkpoint. The peer then sends two malformed reports
and a cancellation that crosses the sender's cancellation.
The sender keeps its scheduled offer, retries the 11-byte checkpoint
once and stops retrying after acknowledging the peer's cancellation.
A second script changes the offset and length of a repeated checkpoint
while keeping the same serial number and matching bytes. Only an exact
replay triggers a second report.

Use `ltpSessions`, `ltpConfirmed` and `ltpCancelled` as counts at each end.
`ltpConfirmedAt` is the last confirmation in seconds. `ltpDelivered`
counts complete block handoffs to BPv7, before application processing.
`ltpDuplicateBlockBytes` counts repeated client bytes, including timer
retries. `ltpAttempts` counts checkpoint or report attempts. Cancellation
requests and received cancellation acknowledgements have separate
counters, `ltpCancelSent` and `ltpCancelAcks`.

## What if the reply arrives at the timeout?

The checker reruns `Segmented` with each timeout set one nanosecond
before the expected reply, exactly at it and one nanosecond after it.
At 1 Mbit/s each byte takes 8 µs to transmit. Add 100 ms of propagation
in each direction to the following frame times.

| Timer | Frames on the wire | Expected wait |
|---|---|---:|
| Sender waiting for the report | Three 62-byte data frames, a 63-byte checkpoint and a 58-byte report | 202.456 ms |
| Sink waiting for the report acknowledgement | A 58-byte report and a 48-byte acknowledgement | 200.848 ms |

The timer fires first on a tie in this simulation. This ordering depends
on the local event schedule. With retries available, a timeout before
or at the reply repeats the checkpoint or report once. A timeout one
tick later leaves the six original frames unchanged.

With zero retries, inspect `SenderTie/Segmented/sensor.pcap` and
`ReceiverTie/Segmented/sensor.pcap`. In the first run the sender cancels
and still acknowledges the late report. In the second the sender has
already confirmed the transfer when the sink cancels. In
`CrossedCancels` the sink cancels while the sender's cancellation is
in flight. Each engine acknowledges the peer's request and ignores
the subsequent reply to its own. The sink delivers once in all three runs.

For a different delay, follow the report serial numbers in
`OutstandingReports/sensor.pcap`. The sender confirms the repaired
block at 2.403512 s. The sink has received the acknowledgement for the
repair by 2.503896 s, but its original report remains outstanding.
Only the reply to that report's retry closes the session at 3.302856 s.

## Contact plan and timer accounting

Use `outages` for sorted, disjoint closures with a positive open interval
between them. For example, `ThreeOutages` configures both engines with

```xml
<outages>
    <gap start="1.5s" end="3s"/>
    <gap start="3.05s" end="5s"/>
    <gap start="5.05s" end="7s"/>
</outages>
```

All outgoing segments wait until the specified end of a closure. The
[physical link script](three-outages.xml) is separate, so the schedule
can differ from actual availability. The original `gapStart` and `gapEnd`
pair retains the single-gap experiment's timing, where the sender
suspends its checkpoint timer and report acknowledgements go straight
to UDP. Use one configuration style at a time.

The sender estimates when the reply could leave the remote engine
using 100 ms propagation plus 1 ms allowance for other delays. In
`Gap`, the sender suspends its timer from 2.05 to 8 s. The expected
reply time moves by 8 − 2.101 = 5.899 s. The two quantities differ
because the receiver could only have replied after the data arrived.
`ltpSuspendedSeconds` sums elapsed pauses across outstanding timers.
Concurrent timers can accumulate more seconds than the outage lasts.

## Experimental profile and evidence

[BundleLtpCla](../../src/ardora/applications/dtn/BundleLtpCla.cc) and its
[segment codec](../../src/ardora/applications/dtn/LtpSegment.h) implement
a bounded subset of [RFC 5326](https://www.rfc-editor.org/rfc/rfc5326.html).

| RFC 5326 sections | Modeled behavior | Controls |
|---|---|---|
| §§3.1–3.2 | Version 0, variable-length integers, reliable data, reports, acknowledgements and cancellation over UDP | [Segment byte vectors and size limits](../../tests/unit/LtpSegment_1.test), PPP captures and malformed peer reports |
| §§6.2–6.8 | Timers, suspension and resumption, checkpoint and report retries | Gap, BriefOutage, ThreeOutages, ReportLoss, AckLoss, Segmented timeout checks |
| §§6.9, 6.11–6.14 | Complete block delivery, synchronous claims, repair, report acknowledgement | Segmented, Repair, OutstandingReports, Reordered, ConcurrentRepair |
| §§6.15–6.20, 6.22 | Cancellation requests, acknowledgements, retry and repair limits | CancelRepair, CancelRetry, CancelReport, SenderTie, ReceiverTie, CrossedCancels, scripted peer |

At `startTime` the adapter offers the current live forwarding records
once to one peer. If the contact is closed, the adapter waits to encode
the block until transmission can begin. A bundle admitted at 1 s, offered
at 3 s and sent at 8 s accumulates 7 s of local residence in its Bundle
Age block. New arrivals during the gap stay outside the original offer.
A missing, replaced or expired record at reopening produces no data.
Retries and repairs use the original transmitted bytes.

Each session carries one unfragmented BPv7 bundle as
reliable (red) data. The agent retains its copy under its existing store
policy. Local expiry bounds data retries. The adapter keeps closed session
IDs to prevent duplicate delivery. `maxSessions` limits distinct IDs
per run (default 16). Simulation RNG draws initialize the serial numbers.

The profile uses 32-bit integers, 1–1,400 client bytes per data segment,
at most 128 initial segments and 65,535 bytes per block. Each checkpoint
requests one report covering the prefix up to its last byte, with at
most 128 disjoint claims. Other client service IDs are discarded. Green
data, split or asynchronous reports, extensions, spray credits and
engine restarts are outside the profile. The adapter submits each batch
to UDP together. The link serializes packets separately. The fixed timer
estimate starts at submission and cannot predict queue delays. These
controls establish neither modem performance nor interoperability with
an independent LTP engine.
