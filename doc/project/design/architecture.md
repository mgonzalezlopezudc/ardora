# Who owns an event?

![Follow two paths from the coastal radio. It confirms the transfer to the ship and forwards the reading to the shore application.](../../src/chapter-art/photorealistic/two-records-of-one-transfer.svg)

At 12.825853 s the shore application gets its first reading. On board the
ship the request is still pending. It takes until 13.465834 s for the ship
to learn that its radio transfer succeeded.

**Who could have recorded each time?** Trace one reading through the
station, then trace one signal through the channel. The answer tells you
where to put the recorder.

Open the network description (NED) to find the station and its connections.
Then read the INI file to see which implementation the run selected. Follow
the event through a gate or signal to the C++ handler that changes the
station’s state. The same network diagram can describe both runs even when
their handlers differ.

## The library boundary

ARDORA adds maritime types under `src/ardora` and uses INET for shared
facilities such as IP, sockets and radio infrastructure. Match the NED
package to the directory below `src`. Import `ardora.node.ais.AisVessel`
for a vessel and `inet.node.inet.StandardHost` for the upstream host.
C++ registrations retain the `inet` namespace. Loading the integrated
maritime fork as well would register the same classes twice.

Keep a maritime specialization local when the upstream extension point
can express it. Imported spectral reception integrates gain across ten
frequency cells while center-frequency mode delegates to INET. A change to
this specialization needs a control for the delegated path. Record
differences introduced by a new upstream pin in `COMPATIBILITY.md`.

## Follow one observation

In the [surface observatory experiment](../guide/experiments.md), the shore
sink receives the first record about 640 ms before the ship learns that
the terrestrial transfer succeeded.

Source 42 generates sequence 0 at 1 s. The buoy decodes the acoustic
packet and passes the record to the ship’s gateway at 3.384 s. The
gateway queues it until service opens at 8 s, then submits a request.
At the base station the exchange splits into two paths.

![The ship sends VDE-TER data to the base station, where delivery splits: the shore sink receives the UDP record at 12.825853 s while the ship receives its radio acknowledgement at 13.465834 s.](gateway-sequence.svg)

The base station hands the record to the shore bridge for UDP forwarding and,
independently, schedules a radio acknowledgement back to the ship. Because
those two paths decouple at the base station, the ship can confirm the radio
exchange even if the shore sink never receives a datagram. The times above
come from run 0 of `ObservatoryVdeTer`; their relative order depends on the
radio schedule and the onward link delay.

Preserve identity and generation time across re-encoding. A retransmission
can consume channel time without creating another measurement.

Give each queue one owner. On handoff, specify who retains a copy, who can
retry and which event cancels the outstanding timer. Test a crash with work
pending and a restart with fresh traffic. If a surviving peer can send a
late reply, check that it cannot complete a new request by mistake.

## Follow one physical input

Mobility supplies endpoint positions. The channel determines arrival delay
and attenuation. The receiver combines the wanted signal, noise and
overlapping arrivals over its listening band. The protocol acts on the
reception outcome. Record the sampling instant at each boundary. In a
moving channel, looking up gain at reception instead of transmission can
select a different dataset row.
