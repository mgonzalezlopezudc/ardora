# Observatory XII · When delivery changes the warning

With terrestrial VHF data exchange (VDE) available, shore had enough high readings to warn
**7.586 s after the first sample**. Closing that service delayed the warning
to 36.000 s even though the same three readings arrived. The first
observation travelled by satellite, while the other two waited aboard
the collection vessel. A later shore contact eliminated the warning
altogether in the vessel-only comparison.

These are fixed controls for a [single synthetic event](../../../showcases/observatoryxii/README.md).
The [packet histories](packets.csv) give absolute times in picoseconds.
The [measurements](summary.csv) count unique shore deliveries among three
generated observations per run. Mean age subtracts each delivered observation's
embedded creation time from its first arrival. Warning delay starts at the
first high reading at 63 s. A dash means no observation of that metric.

| Configuration | Shore deliveries | Mean age (s) | Warning delay (s) | Change from the coastal case |
|---|---:|---:|---:|---|
| Coast | 3/3 | 1.110 | 7.586 | Terrestrial VDE carries all three |
| Orbit | 3/3 | 31.807 | 36.000 | Satellite VDE carries one, BPv7 carries two |
| Vessel | 3/3 | 33.000 | 37.000 | Only BPv7 is ready |
| Expiry | 0/3 | — | — | Vessel contacts shore at 121 s, after all lifetimes end |
| Overlap | 1/3 | 1.053 | — | The last sensor starts 10 ms after the second |
| Collinear | 0/3 | — | — | The AUV moves along the centre line |
| Quiet | 3/3 | 1.110 | — | The third reading is low |
| Hover | 3/3 | 1.110 | 7.586 | The AUV holds its position at (150, 50) m |

## Where the extra time goes

In Orbit the satellite request starts at 64 s, shore receives its data at
96.421 s and the request completes at 101.192 s. While it is outstanding
the gateway reports only BPv7 ready. The second and third observations
reach shore at 98.000 and 99.000 s. The detector therefore warns before
the first request completes. With all three observations on the vessel,
one more bundle occupies the shore contact, moving the last arrival to
100.000 s. These results depend on that contact schedule and gateway
selection rule.

The vessel accepts three bundles in both Vessel and Expiry. Local copies
eventually expire even in Vessel, where all three have been forwarded.
What distinguishes Expiry is zero forwarding submissions and zero shore
receipts. Likewise, the shorter average age in Overlap describes just
one surviving observation, which cannot trigger the detector on its own.

## Acoustic interference and resource use

Each transmission occupies 176.8 ms in a 4,160 Hz band centred at
11,520 Hz. Coast uses six transmissions, three at sensors and three at the
relay. Their combined 1.0608 s of airtime gives 4,412.928 Hz·s after taking
the union of transmitter intervals and multiplying by bandwidth. In Overlap
the two source transmissions coincide for 166.8 ms and the relay forwards
only the first observation. The relay MAC counts one incorrectly received
frame. Two missing reports need not produce two MAC errors. The four
transmissions occupy 0.5404 s in total after removing the overlap, or
2,248.064 Hz·s. This measure describes transmitter use. Propagation changes the
intervals seen at a particular receiver.

Collinear illustrates the distinction. The relay transmits three times
without simultaneous source transmission, yet the buoy MAC records three
incorrect receptions. For the first observation the direct signal ends
at 63 + 0.1768 + 300/1500 = 63.3768 s. The relay starts at 63.2768 s,
by which time it has moved 0.2768 m closer to the buoy since sampling.
With the model's fixed positions during each propagation, the forwarded
signal reaches the buoy about 185 µs before the direct signal ends. This
timing is consistent with interference. An additional release diagnostic
holding the relay at (150, 0) m restored all three deliveries. To repeat
that diagnostic from the showcase with the environment active, run

~~~bash
ardora --release -u Cmdenv -c Collinear -r 0 '--*.relay.mobility.initialX=150m' \
    '--*.relay.mobility.speed=0mps' --result-dir="$(mktemp -d)"
~~~

The [acoustic energy example](../../../examples/acousticenergy/omnetpp.ini)
supplies synthetic electrical loads. Integrating the five acoustic modems'
power traces over all 123 s gives 62.879 J in Coast, including 12.830 J
at the AUV. Continuous idle listening alone at 0.1 W per modem would use
61.5 J. Overlap uses 62.343 J and loses the warning. The runner checks each
integral against the recorded mean power. It also measures the vessel's
VDE uplink transmitter activity, 77.5 ms terrestrial in Coast and 143.899 ms
satellite in Orbit, including access traffic.

To estimate active transmit energy alone, the [gateway sensitivity
profile](../../../showcases/maritimegatewayvde/adaptive/energy.ini) assigns
25 W terrestrial and 12 W satellite transmit power. Multiplying by the
measured airtimes gives 1.938 J and 1.727 J respectively. The satellite
figure covers one observation, whereas the terrestrial figure covers
three. This separate calculation excludes the cost of the vessel's two
BPv7 transfers in Orbit. The native power integrals cover only acoustic
modems. Downlinks, Ethernet, propulsion and sensing remain outside this
comparison.

The [run record](record.json) identifies the prebuilt libraries and inputs
used with OMNeT++ 6.5.0 and INET 4.8.0 in a working tree based on
`0754e9f4`. Release and debug produced identical packet and summary
tables for the eight controls. All runs used seed zero.
The three samples within a run share a path and a schedule. They provide
no estimate of deployment reliability or statistical uncertainty.
