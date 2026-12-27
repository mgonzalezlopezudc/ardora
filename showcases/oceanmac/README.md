# Experimental underwater schedule learning

`UwanMacPeer` demonstrates part of the UWAN-MAC schedule-learning mechanism
above UDP and the configured INET acoustic interface. This is **not a full
UWAN-MAC implementation or an INET MAC**. The underlying MAC still controls
access to the radio. There is no R-MAC state machine in this directory.

Each peer remains awake for an initial period and transmits a synchronization
frame at its configured phase. The frame advertises its next transmission
interval. Receivers use the arrival time and that interval to predict the next
arrival, wake around it, and otherwise put the radio to sleep. At each subsequent
transmission opportunity the peer sends one queued byte-aligned payload or a
synchronization frame. `payloadIn` can accept packets and `payloadOut` emits
received payloads if connected. `initialPackets` supplies fixed test traffic;
payload size and the link MTU limit must fit the configured maximum frame time.
Packets are broadcast, with no destination addressing or delivery confirmation.
A peer schedules local periods using its configured constant clock error.
It advertises a delay in its clock units. The receiver interprets that delay
with its own rate and resets the prediction at each successful reception.
The listen margin must cover relative drift, propagation changes and
serialization variation. A newcomer can choose a uniform random phase and
respond to a neighbor with HELLO. A positive guard moves the following slot
away from predicted receptions and causes a new SYNC in the current slot.
If no slot fits within one more cycle, the old schedule remains in use.
The peer preserves payload bytes and drops packet metadata and protocol tags.

## Reproduce the comparison

From the repository root run `source ./setenv`, then
`python3 showcases/oceanmac/check.py --mode release --output PATH` (or `debug`)
with a fresh directory. The checker exercises the following pairs.

* ScheduleLearning delivers two packets. MissingSync delivers neither,
  because the receiver never learns when to wake.
* LostCycle records one missed transmission, widens its receive margin and
  solicits HELLO in the next transmission. LostNeighbor expires after two
  misses without recovery. The miss count and bounded response delay are
  local experimental choices.
* Join starts one peer at 6 s with a random phase and 35 ppm drift. Guard
  moves one slot with a 400 ms margin. Both deliver the two queued packets.
* Battery and AlwaysOn integrate both radios' piecewise-constant INET power
  vectors from 0 to 17 s with identical deliveries. The total fell from
  1.766 J to 0.746 J with sleep. This is a two-node comparison with selected
  state powers, including 50 mW idle and 1 mW asleep. Multiple competing
  HELLO responses and moving-neighbor drift remain untested.

## Timing primitives

`OceanMacTiming.h` also provides two independent integer-tick calculations. Its
R-MAC helper finds the earliest transmission whose arrival fits a listen window
and avoids the supplied neighbors' protected reception windows. The caller must
supply all relevant windows; it does not infer periodic windows or choose a
random admissible time. Its UWAN helper predicts the next reception by adding
the advertised period to the previous reception. The tests compare the former
against a direct overlap oracle on small integer windows and check invalid
periods and overflow for the latter. Windows are half-open. Propagation passed
to the R-MAC helper shifts transmission start to reception start, excluding
packet airtime.

Sources: Xie and Cui, [R-MAC: An Energy-Efficient MAC Protocol for Underwater
Sensor Networks](https://citeseerx.ist.psu.edu/document?doi=ab82713ef9be5cb9cc810ac1248a65e2eef00d7d&repid=rep1&type=pdf),
§§2.2–2.6; Rodoplu and Park, [An Energy-Efficient MAC Protocol for Underwater
Wireless Acoustic Networks](https://www.scribd.com/document/95305358/10-1-1-99-7082),
§II. R-MAC's latency measurement includes a control packet's airtime; callers
must convert it before using it as a start-to-start propagation delay here.

See [the native R-MAC experiments](../rmac/README.md) for reservation,
latency discovery and retransmission tests on an INET MAC interface.
