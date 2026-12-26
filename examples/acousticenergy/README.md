# Acoustic modem electrical energy

Give a modem five seconds to do absolutely nothing except listen. At 0.1 W
it still spends 0.5 J. Now ask it to send one report across a 150 m link.

The sensor draws 1 W while transmitting. Each second it spends sending adds
0.9 J to the listening baseline. How much does that same report cost the
receiver?

Two stationary hosts exchange one UDP datagram. On each host
`AcousticInterface` reports changes of radio state to
`StateBasedEpEnergyConsumer`. `SimpleEpEnergyStorage` accounts for the time
spent drawing power in each state. Compare the energy remaining at the sensor
and at the buoy after five seconds.

Follow the [ARDORA build instructions](../../README.md#build-and-run-on-linux)
and run from this directory.

    ardora -u Cmdenv -f omnetpp.ini

The electrical power values are synthetic. Receive idle uses 0.1 W, receiving
uses 0.2 W, energy-busy uses 0.3 W, and transmitting uses 1 W. They describe
the modem's electrical consumption independently of the 1 µW acoustic signal
power configured by the acoustic interface. Each host begins with 100 J.

The sensor transmits a 100-byte IPv4 packet with a 23-byte MAC header and
12-byte PHY header. At 1 kbps with a 0.1 s preamble, transmission lasts 1.18 s.
At 5 s the expected residual capacities are 98.438 J at the sensor and
99.382 J at the buoy, with 0.1 s propagation delay. The module fixture
tests/module/AcousticModemEnergy_1.test also checks an energy-busy receiver
and an idle control. These values establish the configured model's arithmetic.
