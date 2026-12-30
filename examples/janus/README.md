# JANUS underwater communication

At 100 ms a sound pulse could already have crossed the 150 m from the
sensor to the buoy. The sensor hasn’t even started sending its eight-byte
JANUS baseline.

Start the clock before the modem listens. Allow 2.2 s for listening, 1.1 s
for the frame and 100 ms for propagation. Look for the first delivery at
3.4 s.

JANUS is a common acoustic signalling format. `JanusApplication` queues the
message and `JanusMac` listens before releasing it to `JanusRadio`. At the
buoy measure the delay between the start of reception and delivery. The
receiver needs the entire frame.

Run `ardora --release -u Cmdenv -c PointToPoint -r 0` from this
directory after [building ARDORA](../../README.md#build-and-run-on-linux).
Locate those three intervals. The remaining examples keep the
original JANUS band and an unextended baseline while changing
what the sender hears or announces.

| Config | What to observe |
| --- | --- |
| `PointToPoint` | A sensor 150 m below a buoy sends its first baseline at 2.2 s. The signal arrives 100 ms later and the buoy delivers it at 3.4 s. |
| `Contention` | Two sensors start 0.5 s apart and share a listener. The second sensor's last initial observation overlaps the first sensor's transmission. Compare its energy-busy windows with the later departures. |
| `AdaptiveBackground` | The point-to-point sender estimates the background from the first 22 windows. Inspect the `backgroundEstimate` vector. |
| `SingleRepeat` | The sensor queues a pair at 0 s. Its announcement departs at 2.2 s, and its follow-up departs at 11.2 s. The buoy delivers them at 3.4 s and 12.4 s. |
| `MobileNodes` | The transmitter moves between stationary points 150 m and 300 m from the buoy. Compare the first two propagation delays, 100 ms and 200 ms. |

Use radio departure and arrival events to measure propagation delay. MAC channel power and busy vectors show how sensed energy affects access. The `baselineReceived:count` scalar records valid deliveries at each application.

`SingleRepeat` enables `announceSingleRepeat` on the source application and `singleRepeatService` on its MAC. The application queues one pair. Its observation must fit in the 26 bits left after the announcement's schedule field. The MAC owns the departure time and uses fixed background sensing for this service.

The configured 1 µW is an equivalent reference-distance power. These configurations demonstrate the simulation's timing and interference rules. Prediction of modem range requires a calibrated acoustic model.

## Follow a complete exchange

Run `ardora --release -u Cmdenv -f environmental.ini -c Observations -r 0`
from this directory. The submerged requester asks the station for both
measurements. The station returns 12.25 °C at 37.5 m and 1482.75 m/s at
83.5 m. Check for one `environmentalResponse:count` at node 0. The request
uses 008-50. The reply uses an ARDORA research format in a Generic Text
Chat frame. The values are scenario inputs.

Two more configurations in the same file isolate the mechanisms.

* In `ChatWake`, three physical tones wake the decoder at node 1. Its
  250 ms startup fits in the 400 ms gap. Expect one detection, no sleeping
  drops and one delivery. A startup longer than 400 ms loses the message.
* In `RepeatChain`, watch the sender listen again before each 12 s
  appointment. Node 1 receives three baselines. Only the first two
  announce a successor.

Both chat examples select the chip receiver. Its hard erasures reflect
the modeled frequency slots and interference. These experiments do not
predict field performance.

## Follow an acknowledgment through a relay

From this directory, run the two configurations in release mode.

```bash
ardora --release -u Cmdenv -f reliable.ini -c ReliableRelay -r 0
ardora --release -u Cmdenv -f reliable.ini -c UnmatchedTransaction -r 0
```

In `ReliableRelay`, station 1 sends OK to station 3 through station 2.
The relay forwards the message and the acknowledgment on separate
acoustic transmissions. Each hop adds 100 ms of propagation and its own
channel access. At node 0 the `reliableAttempt:count` scalar is 1 and
the `reliableResult` vector reaches 1 at 22.6 s. The second configuration
changes only the destination's transaction ID. The sender submits again
at 40 s and records failure at 80 s.

This is a private application experiment using 011-02 Generic Text Chat.
Enable `reliableChat` and MAC `enableChatCargo` at every participant.
Give each a distinct `chatStationId` and configure the same
`reliableSource`, `reliableDestination`, `reliableRelay` and
`reliableId`. Set the relay to −1 for direct delivery. The source sends
one transaction, with at most `reliableRetries` additional submissions.
The timeout includes queueing and channel access. An acknowledgment on
the deadline counts, while a later acknowledgment cannot change a final
failure. A queued copy can still depart after its application timeout.

The ASCII payload begins with `ARDORA-R1 <source> <destination> <id> `
followed by `D <text>` for data or `A` for an acknowledgment. The entire
string must fit the 478-character chat limit. Each frame addresses its
next hop. The destination emits `chatReceived` once and acknowledges
each valid copy. Station identifiers provide routing only. The experiment
assumes a fixed route and a single transaction per run.

## Annex D exchanges

From this directory, after sourcing the project environment, run

```bash
ardora --release -u Cmdenv -f annex.ini -c FirstContact -r 0
```

In [FirstContact](annex.ini), node 0 asks for address 7. Bit 7 in the
peer's occupied mask is set, and the peer itself owns address 0. Node 0
therefore chooses address 1 and announces it. Each node receives two
packets. Inspect `annexJoined:vector` for the selection and
`annexReceived:count` for delivery. Try changing `occupied=128` to
`occupied=0` to observe the shorter exchange that retains address 7.

Use `AcknowledgedChat` for a type 03 message and its acknowledgment,
`UnderwaterAis` for two contacts in one packet, or `EmergencyPosition`
for priority access. The remaining configurations are `EnvironmentalSelection`,
`EmissionControl` and `Venilia`. See the [application profile](../../doc/project/evidence/protocol/janus/standards.md#annex-d-applications)
for the scope of each exchange.

Set `mac.enableAnnexD` on both nodes and give each application a dedicated
`annexRole`. A sender submits once at `startTime`. A peer replies only with
`annexRespond=true`. Set `classUserId` and `applicationType` on the sender.
Use space-separated decimal integers in `annexFields` and `annexReplyFields`,
in wire units. Omitted numeric fields normally encode zero. For chat and
emergency types 01–03 set the two addresses through `chatStationId` and
`chatDestinationId`. For clear chat use `chatText`. Cargo automatically
selects a sufficient reservation unless `annexReservation` specifies the
index. Emission control always needs an explicit index.
