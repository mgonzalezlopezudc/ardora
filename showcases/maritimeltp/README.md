# Did the upload finish before the vehicle submerged?

In `Gap`, the vehicle sends one observation at 2 s and loses the link at
2.05 s. The observation reaches the sink at **2.100888 s**. The first
evidence of reception arrives back at the vehicle at **8.100464 s**.
An application that sends a second copy after a second of silence would
spend airtime on a record the receiver already has.

From the ARDORA root, build the release pair and run

```bash
source ./setenv
python3 tests/maritime/harbour_services.py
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
delay apply in every run. Of this pair, only `Gap` tells the LTP engines about the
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

## Profile limits

[BundleLtpCla](../../src/ardora/applications/dtn/BundleLtpCla.cc) implements
an experimental single-session, single-peer subset of
[RFC 5326 §§3 and 6](https://www.rfc-editor.org/rfc/rfc5326.html).
It uses UDP, engine and session identifiers, variable-length integers,
an end-of-block checkpoint, one full reception claim and report
acknowledgement. Serial numbers use the simulation RNG. There is one
whole bundle up to 1,400 bytes, no spray credits and no restart. The
agent retains its copy under its existing store policy. Local expiry
bounds data retries. LTP confirmation does not retire the BPv7 record.

The sender estimates when the reply could leave the remote engine
using 100 ms propagation plus 1 ms allowance for other delays. In
`Gap`, the sender suspends its timer from 2.05 to 8 s. The expected
reply time moves by 8 − 2.101 = 5.899 s. The two quantities differ
because the receiver could only have replied after the data arrived.
`ltpSuspendedSeconds` records elapsed suspension up to confirmation,
expiry or the simulation horizon.

A fixed timeout and an optional single return gap replace a link-state
provider and round-trip estimator. Partial claims, multiple data
segments, unreliable data, cancellation exchanges and extensions are
outside this profile. These runs exercise contact timing, without
establishing modem performance or interoperability with another LTP engine.
