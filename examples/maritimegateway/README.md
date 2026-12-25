# Maritime observation gateway

How much later does a reading reach shore if you replace a cable
with a radio? The sensor sends a UDP observation to a buoy 150 m
above it. Both networks use the same source, gateway and sink.
The acoustic and surface subnets are separate, so the buoy creates
a new datagram for the last hop.

`MarineObservationSource` gives each sample a sequence number.
`MarineObservationGateway` creates a new packet for the second leg. Find the
same number at `MarineObservationSink` to compare delays over the two routes.

After [building ARDORA](../../README.md#build-and-run-on-linux),
run both configurations here. Look for the record at 3.384 s
at the buoy before comparing the two receipt times ashore.

```sh
ardora -u Cmdenv -c AcousticToWired
ardora -u Cmdenv -c AcousticToRadio
```

`AcousticToWired` connects the buoy to shore with Ethernet.
`AcousticToRadio` uses a separate unit-disk radio medium for the surface
link. The latter is an idealized range model. The acoustic link uses a 1 kbps
reference profile, a 256-byte IPv4 MTU and a 2-second ARP retry timeout. The
configured maximum observation payload is 205 bytes, accounting for the IPv4,
UDP and observation headers. The radio medium's 1500 m/s propagation speed
gives 0.1 seconds of propagation delay over the 150 m acoustic path.

The observations and link parameters are synthetic. Sink uniqueness counters
and gateway submission counters can be inspected in the scalar results. A
gateway submission records handoff to UDP, while the sink reports arrivals.
