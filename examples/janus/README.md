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
| `SampleReceiver` | The buoy demodulates 48 kHz samples with a varying chip clock and two echoes. Compare delivery times with `PointToPoint`. |
| `ContinuousSamples` | Buffer arriving waveforms on a common clock, vary the channel, track the sampling rate and schedule a 5 ms tail. First delivery occurs at 3.405 s. |
| `AutonomousReceiver` | Scan during idle noise, sense power before gain and attempt cancellation after decoding. |
| `AdaptiveReceiver` | Compare staged acquisition, multiple candidates, channel fitting and motion within each frame. |
| `Contention` | Two sensors start 0.5 s apart and share a listener. The second sensor's last initial observation overlaps the first sensor's transmission. Compare its energy-busy windows with the later departures. |
| `AdaptiveBackground` | The point-to-point sender estimates the background from the first 22 windows. Inspect the `backgroundEstimate` vector. |
| `SingleRepeat` | The sensor queues a pair at 0 s. Its announcement departs at 2.2 s, and its follow-up departs at 11.2 s. The buoy delivers them at 3.4 s and 12.4 s. |
| `MobileNodes` | The transmitter moves between stationary points 150 m and 300 m from the buoy. Compare the first two propagation delays, 100 ms and 200 ms. |

Use radio departure and arrival events to measure propagation delay. MAC channel power and busy vectors show how sensed energy affects access. The `baselineReceived:count` scalar records valid deliveries at each application.

`SingleRepeat` enables `announceSingleRepeat` on the source application and `singleRepeatService` on its MAC. The application queues one pair. Its observation must fit in the 26 bits left after the announcement's schedule field. The MAC owns the departure time and uses fixed background sensing for this service.

The configured 1 µW is an equivalent reference-distance power. These configurations demonstrate the simulation's timing and interference rules. Prediction of modem range requires a calibrated acoustic model.

## Receive passband samples

Run `ardora --release -u Cmdenv -c SampleReceiver -r 0` in this directory.
In 30 s the buoy should record six deliveries. Its first baseline still
arrives at 3.4 s. The receiver performs the sample calculations within the
reception decision, so the simulation schedules no additional sample events.

To use the receiver elsewhere, choose the same band and chip multiplier on both radios,
leave `chipDecoding = false` and `preambleAcquisition = false`,
and enable `radio.receiver.sampleDecoding` on the receiving node. For example,

```ini
*.node[0].radio.transmitter.tukeyWindow = true
*.node[1].radio.receiver.sampleDecoding = true
*.node[1].radio.receiver.sampleDopplerVariation = 0.003
*.node[1].radio.receiver.sampleEchoSpacing = 120
*.node[1].radio.receiver.sampleEchoGains = "0.35 0.2"
*.node[1].radio.receiver.sampleEqualization = true
```

The example varies the sampling rate by ±0.3% over one sinusoidal cycle per
frame. The two echoes arrive 120 and 240 samples after the direct path,
equivalent to 2.5 and 5 ms at 48 kHz. Their amplitudes are 35% and 20% of
the direct arrival. Echoes add energy without renormalizing the direct path.
Set `sampleEchoGains = ""` for direct propagation alone. Enable
`modelDoppler` to include radial motion from the mobility modules.

The receiver searches the first four chips of its buffered arrival for the
known preamble. By default `compensateDoppler` searches ±2% at acquisition
and `sampleTracking` corrects timing and rate as data arrive. Disable
tracking to hold the initial estimate fixed. The optional equalizer uses
the preamble to estimate one filter for the frame. The chip model's
`minimumPreambleHits` and `snirThreshold` do not select sample decisions.
Successful packets carry `JanusAcquisitionInd` with the initial frequency
scale and the number of preamble tones stronger than their paired alternatives.

The receiver mixes overlapping compatible JANUS arrivals before demodulation.
It represents other interference and background power as Gaussian noise with
the same in-band power per chip. Change `sampleNoiseSeed` between noise
replications. A receiver ID and arrival tick distinguish individual draws.
The default medium supplies the nominal frame duration and overlap set.
Doppler stretch and echo tails stay local to the decision with that medium.

## Schedule delayed samples

Run `ardora --release -u Cmdenv -c ContinuousSamples -r 0` for the
[second example](omnetpp.ini). Its [impulse response](sample-channel.csv)
contains three time snapshots. Linear interpolation changes the tap gains
during the first frame. The first burst starts at 2.2 s, propagates for
100 ms and occupies 1.1 s on the direct path. The medium keeps the channel
open for another 5 ms, so the first frame is delivered at 3.405 s.
The 30 s run yields six received baselines.

Use these settings together for the timed receiver.

```ini
*.radioMedium.propagation.typename = "JanusSamplePropagation"
*.radioMedium.propagation.tailDuration = 5ms
*.radioMedium.analogModel.typename = "JanusSampleMediumAnalogModel"
*.node[1].radio.receiver.sampleDecoding = true
*.node[1].radio.receiver.sampleContinuous = true
*.node[1].radio.receiver.sampleChannelFile = absFilePath("sample-channel.csv")
*.node[1].radio.receiver.sampleAdaptive = true
*.node[1].radio.receiver.sampleClockPpm = 80
```

The timing model freezes radial velocities at emission. With sound speed
`c` and source and receiver velocities `vs` and `vr` along the source-to-receiver
axis, the leading edge arrives after `range / (c - vr)`. The received
duration is the transmitted duration times `(c - vs) / (c - vr)` plus
`tailDuration`. This model applies radial motion automatically. Set the
medium-wide tail to cover the longest configured delay, including both
echoes and imported taps. It reserves that duration even when an individual
tap is weak. Carrier sensing uses the mean direct-path spectrum over the
scheduled interval. Sample mixing applies the individual gains and delays.

The receiver stores compatible arrivals on a shared sample timeline until
the medium retires them. Gaps occupy no buffer space. At each eligible
reception end it searches the buffered interval, including eight chips before
the nominal onset. `sampleBlind` enables the same search on a single
reception buffer without continuous buffering. Both search modes infer
generic chat length from the header and otherwise return a baseline.
Use the duration-based mode for other cargo layouts. The detector selects
one dominant candidate per attempt. It does not initiate attempts during
idle periods. Noise, gain control and quantization run per decision.

The grid uses 300 samples per reciprocal tone spacing. This keeps the
highest Band E tone below Nyquist. A positive `sampleClockPpm` increases
the actual sampling rate without changing the transmitter or propagation
clock. Use positive powers of two for `chipMultiplier`, allowing sufficient
medium transmission duration and memory for the longest frame.

| Band | Nominal samples/s | Base chip duration |
|---|---:|---:|
| A | 48,000 | 6.25 ms |
| B | 24,000 | 12.5 ms |
| C | 30,000 | 10 ms |
| D | 48,000 | 6.25 ms |
| E | 75,000 | 4 ms |

`sampleAdaptive` starts with the preamble filter, then blends it with
updates estimated from groups of 32 completed chip decisions. Incorrect
decisions can degrade later updates. See the [front-end parameters](../../audit/janus/front-end.md),
[channel import guide](../../audit/janus/sample-channel.md) and
[native comparisons](../../audit/janus/qualification.md#native-simulation).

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
`annexRole`. By default a sender submits once at `startTime`. A peer replies only with
`annexRespond=true`. Set `classUserId` and `applicationType` on the sender.
Use space-separated decimal integers in `annexFields` and `annexReplyFields`,
in wire units. Omitted numeric fields normally encode zero. For chat and
emergency types 01–03 set the two addresses through `chatStationId` and
`chatDestinationId`. For clear chat use `chatText`. Cargo automatically
selects a sufficient reservation unless `annexReservation` specifies the
index. Emission control always needs an explicit index.

### Optional application behavior

* For [acknowledged chat](../../tests/protocol/janus/JanusCumulativeChat.test), set the sender's `annexChatMessages="A|B|C"`, leave `chatText` empty and use `annexFields="ackInfo=1 id=7"`. The first submission occurs at `startTime` and the rest follow at `sendInterval`. Set `annexCumulativeAck=true` and `annexChatStartId=7` on the responding peer. A single positive cumulative reply for ID 9 can settle all three messages. Each settlement emits `annexAcknowledged`.
* For [two SALSA neighbours](../../tests/protocol/janus/JanusSalsaNeighbours.test), set `salsaExpectedNeighbours=2` on the requester. Give the responders distinct addresses and stagger their replies with `salsaResponseDelay`. The fixture delays the second peer by 25 s to let the first peer finish sending its mask.
* To apply [emission control](../../tests/protocol/janus/JanusEmissionControl.test), set `mac.honorEmissionControl=true` on the receiving node. For example, `annexFields="complete=1 reduction=20"` requests a 20 dB reduction across the entire band. The reservation still blocks ordinary traffic.
* For [environmental receiver selection](../../tests/protocol/janus/JanusEnvironmentalModem.test), set `environmentalModemEnabled=true` and supply one or both radio paths through `environmentalBandCRadio` and `environmentalBandERadio`. Use dedicated, initially off JANUS receivers with immediate switching and no local transmissions. A supported BATHY or VELO request activates the selected receiver and turns the other off. An unavailable or unsupported selector emits `environmentalModemSelection=-1` and leaves the current selection unchanged.

### Acquire a moving source

For an experiment with a constant radial velocity, configure the transmitter
and receiving radio as in [JanusAcquisition](../../tests/protocol/janus/JanusAcquisition.test).

```ini
*.source.radio.transmitter.tukeyWindow = true
*.sink.radio.receiver.chipDecoding = true
*.sink.radio.receiver.preambleAcquisition = true
*.sink.radio.receiver.minimumPreambleHits = 30
*.sink.radio.receiver.modelDoppler = true
*.sink.radio.receiver.compensateDoppler = true
```

With a stationary sink, a source moving away at 15 m/s and sound speed
1500 m/s, the expected scale is 1500/1515. The nearest search point is
0.990. Inspect the received packet's `JanusAcquisitionInd` for the selected
frequency scale and matched chip count. Turn off `compensateDoppler` to
keep the physical shift and test a fixed-frequency receiver. Keep the
separate acoustic path-loss Doppler penalty disabled for this comparison.
The model uses the medium's arrival time and holds the estimate through
the burst.

### Send a legacy baseline

Set `app.packetVersion=3` and `mac.transmitLegacy=true` on the source,
then enable `mac.acceptLegacy` at the sink. Transmission and reception
are independent options. Both default to version 4 only. With
`mac.enableChatCargo` on both nodes, `app.sendChat` can also carry generic
text with a version 3 header. This local extension uses the version 4
text layout with Annex E timing. It has no demonstrated interoperability
with historical modems.

### Exchange environmental observations

Use [AnnexEnvironmentalResponse](../../tests/protocol/janus/JanusAnnexEnvironmentalResponse.test)
for a dedicated 008-50 sender and responding peer. Set `annexRespond` and
`environmentalResponseEnabled` on the peer, enable Annex D and chat cargo
on both MACs and pair their station and destination IDs. The peer sends
one private ARDORA-ENV1 observation per requested BATHY or VELO field.
A mixed request containing an unsupported field gets no partial reply.

## Detect frames on the radio clock

Run `ardora --release -u Cmdenv -c AutonomousReceiver -r 0` to let
both radios sample during quiet intervals as well as transmissions.
Use this mode to study false triggers, weak packets and contention.
It costs CPU time even on an idle channel. All sample modes remain opt-in.

```ini
*.radioMedium.propagation.typename = "JanusSamplePropagation"
*.radioMedium.analogModel.typename = "JanusSampleMediumAnalogModel"
*.node[*].radio.receiver.sampleAutonomous = true
*.node[1].radio.receiver.sampleCancellation = true
*.node[0].mac.backgroundEstimationMode = "adaptive"
```

The radio advances every 16 base chip periods (100 ms on Band A).
The detector scans 66 transmitted chip periods at a time, advancing by
32 chips. A candidate needs at least 20 matching preamble chips and a
mean normalized tone energy of at least `sampleDetectionThreshold`
(default 0.12). Reducing this threshold admits weaker candidates and can
increase false triggers. The header determines whether to wait for
011-02 chat cargo. Other applications return a baseline only. Allow
one guard chip and the next radio tick for delivery. Switching out of
receive mode abandons partial frames.

The front end retains noise and gain state across windows. The MAC
measures power in the 26 tone bins before gain and clipping. Compatible
JANUS waveforms add coherently. Other signals contribute equivalent
noise based on their in-band energy over each processing interval.
Consequently a short generic pulse can spread across that interval.
The example also enables a moving surface and a fixed seabed. See the
[ray geometry](../../audit/janus/rays.md) and
[front-end parameters](../../audit/janus/front-end.md).

Inspect the receiver scalars `sample searches`, `sample triggers`,
`sample rejected`, `sample decoded` and `sample cancellations`.
A trigger starts a candidate. It can fail validation or still be pending
at the end of a run. A cancellation counts a subtraction, even if the
retry finds no other frame. Compare delivered bytes against known inputs
to measure misses and false deliveries. The [qualification matrix](../../audit/janus/matrix.md)
does this for synthetic recordings across Bands A–E.

## Compare acquisition at low signal power

Run `ardora --release -u Cmdenv -c AdaptiveReceiver -r 0` for the
combined example. For a controlled comparison change only the receiver
options on the same recordings with the [paired runner](../../audit/janus/stats.md).
The example also changes propagation and cancellation.

| Receiver parameter | Default | Effect when enabled |
| --- | ---: | --- |
| `sampleAdaptiveDetection` | false | Set the threshold to 3.5 times the median candidate score, bounded by 0.015 and `sampleDetectionThreshold`. |
| `sampleMaxHypotheses` | 1 | Retain up to eight distinct timing and Doppler peaks per scan. |
| `sampleStagedSearch` | false | Screen at half-chip intervals and 0.5% frequency steps before searching nearby cells at full resolution. |
| `sampleCancellationPasses` | 1 | Limit each candidate to one through eight successive subtractions with `sampleCancellation` enabled. |
| `sampleCancellationDelay` | 0 | Fit one stationary channel from delay zero through this many samples (1–128). Zero retains the per-chip fit. |

The pilot score averages normalized tone energy over 32 chips. Most
time and frequency offsets miss the pilot, so their median estimates
the local background score. The factor 3.5 is a simulation choice. A
persistent structured interferer can raise that estimate. Staged search
refines cells reaching 70% of the threshold to allow for mismatch on
the coarse grid. It can miss a peak between cells. Inspect
`sample spectral projections` for the number of uncached 300-sample
tone projections. This count excludes refinement and decoding costs.

With `continuousMotion` enabled on `JanusSamplePropagation`, the
receiver interpolates each ray's arrival time and gain across the frame.
For example, `sourceAccelerationZ = -0.2` applies a downward acceleration
of 0.2 m/s² during each transmission. This local extrapolation leaves
the mobility module's trajectory between transmissions unchanged.
