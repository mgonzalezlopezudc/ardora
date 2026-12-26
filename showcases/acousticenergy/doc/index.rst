What does one acoustic report cost?
===================================

The buoy gets its 72 bytes either way. Ask the sensor about the difference
between sending them all at once and sending 36 bytes twice. Its battery is
down an extra 0.5436 J in the second run.

The preamble and headers go out twice. The modem also draws power between
frames. How much of that battery bill would you have paid if you’d sent
nothing?

Compare the two packet sizes on the same 150 m link in ARDORA.
First let both modems listen for five seconds. Then measure each
workload over those same five seconds. Subtract the listening
baseline at each end to find the extra cost of sending and receiving.

.. figure:: budget.svg
   :width: 100%
   :alt: Sensor energy increases from 0.5000 J while listening to 1.5620 J with one frame and 2.1056 J with two. The buoy uses less energy in both active runs.

   Each bar starts with the energy needed to listen for five seconds.
   The colored extension measures the extra energy of transmitting or
   receiving instead of listening.

.. video:: acousticenergy-packets.mp4
   :width: 100%
   :align: center

``TwoReports``, run 0. Two 36-byte reports each occupy the transmitter for
892 ms. Count how often the buoy must receive the framing overhead.

Where the watts go
------------------

The transmitting modem uses electricity to produce sound. The receiving modem
uses electricity even in silence. Which power should you measure?

*Acoustic power* tells you how strong the sound is. :ned:`AcousticRadioMedium`
accounts for the energy lost on the way to the buoy’s hydrophone, the
underwater microphone.

*Electrical power* tells you how fast the battery runs down. In
:ned:`AcousticEnergy`, INET’s ``StateBasedEpEnergyConsumer`` follows the radio
as it switches between listening, receiving and transmitting. Compare the
areas under the sensor’s power curves over the same five seconds. Check
delivery at the buoy separately.

Here the transmitter radiates 1 µW into the acoustic channel while its
electrical energy consumer draws 1 W during transmission. Treat these as
independent synthetic parameters: adjusting the acoustic link budget alone does
not alter the consumer's state power table. In this experiment, a powered radio
draws :math:`P_{\mathrm{idle}} = 0.1\text{ W}` while listening,
:math:`P_{\mathrm{rx}} = 0.2\text{ W}` while receiving, and
:math:`P_{\mathrm{tx}} = 1\text{ W}` while transmitting.

Because electrical power is the rate of energy expenditure, total energy over a
window of duration :math:`T` is the sum of each operating state's power
multiplied by its duration:

.. math::

   E = P_{\mathrm{idle}} T_{\mathrm{idle}}
     + P_{\mathrm{tx}} T_{\mathrm{tx}}
     + P_{\mathrm{rx}} T_{\mathrm{rx}}
     = P_{\mathrm{idle}} T
     + (P_{\mathrm{tx}} - P_{\mathrm{idle}})\,T_{\mathrm{tx}}
     + (P_{\mathrm{rx}} - P_{\mathrm{idle}})\,T_{\mathrm{rx}}.

The second form separates the baseline listening floor from the incremental cost
of active communication. In the silent control, each node spends the entire 5 s
window listening, consuming 5 s × 0.1 W = 0.5 J.

Counting the bytes on the channel
---------------------------------

Open ``examples/acousticenergy/omnetpp.ini`` to inspect the protocol stack. The
sensor runs `UdpBasicApp <https://inet.omnetpp.org/docs/4.8/api/types/inet.applications.udpapp.UdpBasicApp.html>`__ and the buoy runs `UdpSink <https://inet.omnetpp.org/docs/4.8/api/types/inet.applications.udpapp.UdpSink.html>`__, each attached to an
:ned:`AcousticInterface`. `GlobalArp <https://inet.omnetpp.org/docs/4.8/api/types/inet.networklayer.arp.ipv4.GlobalArp.html>`__ resolves addresses statically so that the
first observation leaves immediately without an extra control exchange. Both
nodes remain stationary and all application traffic flows toward the buoy.

UDP and IPv4 add 28 bytes to the 72-byte payload. The MAC adds 23 more and the
physical layer adds another 12. Each packet therefore carries 63 extra bytes.
A single report therefore places 72 + 63 = 135 bytes on the link. At a bitrate
of R = 1,000 bit/s with a preamble duration of :math:`T_{\mathrm{preamble}} =
0.100\text{ s}`, the frame's on-air duration is

.. math::

   T_{\mathrm{frame}} = T_{\mathrm{preamble}} + \frac{8 L_{\mathrm{total}}}{R}
   = 0.100 + \frac{8 \times 135}{1{,}000} = 1.180\text{ s}.

Starting at 1 s, the sensor transmits until 2.180 s. At a sound speed of
1,500 m/s over the 150 m path, the 100 ms propagation delay shifts the buoy's
reception window to 1.100–2.280 s without extending its 1.180 s duration. Using
the incremental energy formula above, the sensor spends an extra
1.180 × (1 − 0.1) = 1.062 J above listening, whereas the
buoy spends only 1.180 × (0.2 − 0.1) = 0.118 J.

Splitting the observation into two 36-byte reports doubles the framing and
preamble overhead. Each packet now carries 36 + 63 = 99 bytes and
occupies 0.100 + 792 / 1,000 = 0.892 s, for a combined active
duration of 1.784 s. That additional 0.604 s of channel occupancy buys nothing
except a second preamble and a second set of protocol headers. Predict the extra
joules required at each endpoint before running the simulations.

Running the three cases
-----------------------

Use an INET build with Power support. Start in ``showcases/acousticenergy``.
The configuration inherits the example's radio and power models: ``Listening``
removes the sensor application, while ``TwoReports`` transmits at 1 and 3 s so
both receptions complete cleanly within the 5 s window.

.. literalinclude:: ../omnetpp.ini
   :language: ini

.. code-block:: sh

   for c in Listening OneReport TwoReports; do
       ardora --release -u Cmdenv -c "$c" -r 0 || exit 1
   done
   opp_scavetool query -l -T s -f 'name =~ "powerConsumption:timeavg" OR name =~ "packetReceived:count"' results/*.sca

With Matplotlib installed, run ``python3 plot.py results budget.svg`` to verify
delivery counts and energy totals against the state durations and regenerate the
figure.

When inspecting scalars, select the two ``energyStorage`` modules and the
buoy's application. `StateBasedEpEnergyConsumer
<https://inet.omnetpp.org/docs/4.8/api/types/inet.physicallayer.wireless.common.energyconsumer.StateBasedEpEnergyConsumer.html>`__
adjusts power draw whenever the radio changes state, while
`SimpleEpEnergyStorage
<https://inet.omnetpp.org/docs/4.8/api/types/inet.power.storage.SimpleEpEnergyStorage.html>`__
integrates the cumulative demand. Multiply the time average :math:`\bar{P} = E
/ T` by 5 s to recover the energy. This includes the time spent listening
after the last packet. Simply averaging the samples gives too much weight to
periods when the radio changes state often.

Comparing the results
---------------------

.. list-table::
   :header-rows: 1

   * - Run
     - Packets at buoy
     - Sensor mean
     - Buoy mean
     - Pair energy
   * - ``Listening``
     - 0
     - 0.10000 W
     - 0.10000 W
     - 1.0000 J
   * - ``OneReport``
     - 1
     - 0.31240 W
     - 0.12360 W
     - 2.1800 J
   * - ``TwoReports``
     - 2
     - 0.42112 W
     - 0.13568 W
     - 2.7840 J

Splitting the 72-byte report costs the sensor an extra 0.5436 J, about 35%
of its energy for one report. The buoy spends another 0.0604 J. Subtract the
1.0000 J silent control from the pair’s energy and divide by 72 delivered
bytes. One packet costs about 16.4 mJ/byte and two cost 24.8 mJ/byte.

**Try changing the observation period.** Extend the simulation to 10 s without
changing the application stop times: each node will spend an extra 0.5 J
listening, causing its time-averaged power to drop even as total energy rises.
If an instrument instead duty-cycles into sleep mode between reports, its
sleep power and wake-up latency require a dedicated power model.

Still, smaller packets have a real operational role. Over a noisy or contested
channel, losing a single long frame forfeits the entire observation. Here both
transfers succeed without contention; continue with
:doc:`../../acousticnetwork/doc/index` to see what happens when a second sensor
starts transmitting on the same medium.
