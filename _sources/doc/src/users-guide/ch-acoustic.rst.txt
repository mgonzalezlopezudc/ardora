.. _acoustic-and-optical-links:
.. _ug:cha:acoustic:

17. Acoustic modems and packet reception
========================================

.. image:: ../chapter-art/users-guide/ch-acoustic.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends sound and light to a vehicle.

At 1 s a seabed sensor starts sending a 72-byte reading. A buoy
150 m overhead begins to hear it at 1.100 s. How long must the
buoy wait for the rest of the message? At that instant the sensor
has only just finished sending the preamble.

Transmission time and propagation delay
---------------------------------------

**Propagation delay** is the time a signal takes to travel between
endpoints. **Transmission time**, or airtime, is the interval during which
the sender puts the frame on the channel. The two intervals overlap. The
first bits can be travelling while later bits are still being sent.

The sensor starts at 1 s. The leading edge travels 150 m at
1,500 m/s and arrives at 1.100 s. The trailing edge must travel
the same distance after the modem finishes sending.

For a 72-byte payload, count 8 bytes of UDP header, 20 of IPv4,
23 of acoustic MAC and 12 of physical header. That adds **63 bytes**
to every packet in this example.

The complete frame carries 135 × 8 = 1,080 bits. Sending those bits
takes 1.080 s at 1,000 bit/s. The preamble takes another 0.100 s.
The last bit leaves at 2.180 s and arrives at **2.280 s**. Transmission
and reception overlap, so the 100 ms travel time enters the sum once.

Compare this with the :doc:`gateway experiment <ch-maritime>`.
Both paths are 150 m long and both modems run at 1,000 bit/s.
Here the address is already known, so a single crossing suffices.
The packet is larger, yet it arrives sooner. Compared with the
:doc:`first tutorial link </tutorials/maritime/doc/index>`, the
modem is ten times slower and the buoy six times farther away.

.. figure:: maritime/airtime.svg
   :width: 100%
   :alt: A 1.18 s transmission starts at 1 s. The receiver sees the same interval 100 ms later.

   Transmission time vs. propagation delay for a 72-byte UDP report over 150 m
   of water at 1,500 m/s. Both edges shift by 100 ms. At 2.180 s the
   sensor has finished sending, but the last 100 bits are still in
   the water.

What does a second packet cost?
--------------------------------

Suppose the sensor splits its 72 bytes into two 36-byte reports.
The payload stays the same, but the sensor sends the 63 bytes of
headers and the preamble twice. Predict how much longer it transmits.

* One packet occupies the transmitter for 1.180 s.
* Each smaller packet takes (36 + 63) × 8 / 1,000 + 0.100 = 0.892 s.
  Two take 1.784 s, an extra **0.604 s**.

Acoustic links in ARDORA
------------------------

Begin with a stationary pair and the 72-byte reading. The model
separates the network interface on each host from the radio medium
they share. You can change channel access on both hosts without
changing how sound propagates between them.

.. figure:: maritime/acoustic-optical-scenario.svg
   :width: 100%
   :align: center
   :alt: Three physical link scenarios: a 150 m seabed-to-buoy acoustic path, a 10 m aligned blue-green optical beam with 20 degree half-angle, and a moving AUV experiencing sound-speed profiles, ocean currents, and Doppler shift.

   Start with the vertical acoustic path in A. Panel B previews the
   fixed 10 m optical link in :doc:`Chapter 18 <optical>`. Panel C
   adds motion and the depth-dependent effects from :doc:`Chapter 13
   <water-column>`.

Two hosts on one medium
-----------------------

Run ``PointToPoint`` in ``examples/acousticnetwork``. Both hosts
are at z = 0 m, with 150 m between them horizontally. The sketch
put the receiver above the sensor. The direct travel time is the
same because both paths are 150 m long and sound speed is constant.
A depth-dependent profile could break that equivalence.

Run 0 uses
:ned:`AcousticInterface` (immediate transmit), while run 1 switches to
:ned:`AcousticCsmaInterface` (carrier-sense access). Both hosts need compatible
radio parameters, a shared :ned:`AcousticRadioMedium`, and IPv4 routes (the
example uses global ARP to isolate the data exchange from address-resolution
chatter).

For a fixed version of run 0, give each host one interface. The
first five lines set the same modem parameters at both ends.
The last three belong to the medium.

.. code-block:: ini

   **.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 1000bps
   **.wlan[0].centerFrequency = 11520Hz
   **.wlan[0].bandwidth = 4160Hz
   *.radioMedium.propagation.propagationSpeed = 1500mps
   *.radioMedium.mediumLimitCache.maxTransmissionDuration = 4s
   *.radioMedium.backgroundNoise.power = -100dBm

Run 1 uses 21 bytes for the MAC header and frame check sequence
together. Two fewer bytes save 16 ms. Does the packet arrive earlier?
From ``examples/acousticnetwork``, compare the radio starts and the
packet events at the sink.

.. code-block:: bash

   results=$(mktemp -d)
   for run in 0 1; do
       ardora --release -u Cmdenv -c PointToPoint -r "$run" \
           --result-dir="$results/$run" --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%d] ' > "$results/$run.log"
       grep -E 'backoff period set|Transmission started:|Event.*UdpBasicAppData.*sink.app' "$results/$run.log"
   done

In run 0 the sensor transmits at 1 s and the sink receives at
2.280 s. In run 1 the MAC draws a random backoff of three 100 ms
slots even though no other host is sending. The frame starts at
1.300 s and arrives at 1.300 + 1.164 + 0.100 = **2.564 s**.
The 300 ms wait outweighs the 16 ms saving. A different backoff
draw could change the comparison.

Check ``packetReceived:count`` at ``sink.app[0]``. Both runs record
one packet. In these runs the ``endToEndDelay:histogram`` at the
same sink has zero samples, so use the event times for this check.

If you reduce the bit rate or increase the payload, check that
``mediumLimitCache.maxTransmissionDuration`` still covers the
longest frame.

Measuring the cost of the second preamble
-----------------------------------------

Run ``Listening``, ``OneReport`` and ``TwoReports`` in
``showcases/acousticenergy``. The sensor draws 0.1 W while listening
and 1.0 W while transmitting. Each second of transmission replaces
one second of listening, adding 0.9 J to the listening baseline.

1. In ``Listening``, the sensor uses 5 × 0.1 = **0.5000 J**.
2. In ``OneReport``, it uses 0.5000 + 1.180 × 0.9 = **1.5620 J**.
3. In ``TwoReports``, it uses 0.5000 + 1.784 × 0.9 = **2.1056 J**.
   Splitting the report costs the sensor **0.5436 J** in this setup.

.. figure:: maritime/acoustic-framing-cost.svg
   :width: 100%
   :align: center
   :alt: Stacked bars comparing OneReport (1.180 s airtime, 1.5620 J) against TwoReports (1.784 s airtime, 2.1056 J) showing the duplicated 0.100 s preamble and 63 bytes of headers.

   Compare the purple and orange sections with the green payload.
   Splitting the report doubles the fixed cost. It might still help
   if a link drops long frames more often. These runs deliver both
   halves, so they measure only the cost of the extra framing.

Check ``powerConsumption:timeavg`` on ``sensor.energyStorage``. Multiply
the mean power by the 5 s run length. For example, ``OneReport``
records 0.3124 W, giving 1.5620 J. The last recorded battery sample
can precede the end of the run and miss part of the final listening
interval.

For a modem that also receives data, include each state it visits.
For three states the calculation is
:math:`E = P_{\text{tx}} T_{\text{tx}} + P_{\text{rx}} T_{\text{rx}} + P_{\text{idle}} T_{\text{idle}}`.
Use the electrical power drawn by the modem. The acoustic power
emitted into the water describes the signal reaching other nodes.

What determines whether the packet arrives intact?
--------------------------------------------------

A signal can reach the buoy and still be too weak to decode.
Even a strong signal can be lost when another transmission
overlaps it. The **signal-to-noise-and-interference ratio** (SNIR)
compares the wanted signal power with the combined power of noise
and interference. A receiver can use a threshold on that ratio
or use it to look up a packet error rate (PER).

.. figure:: maritime/acoustic-model-selection.svg
   :width: 100%
   :align: center
   :alt: Three ways to obtain the channel gain and delay, alongside examples of threshold reception, fixed modem airtime and a packet error table.

   Start on the left. Where will the gain and travel time come
   from? Then look on the right. Do you need to predict decoding
   or to reproduce the time a particular modem occupies the channel?

**To study interference**, start with :ned:`AcousticReceiver`.
First check that the signal falls in the listening band and meets
the sensitivity requirement. Then compare its SNIR with the
decoding threshold. A separate energy threshold determines when
the receiver reports a busy channel. Hearing activity and decoding
a packet are two different decisions.

**To study scheduling**, run ``Quiet`` in ``showcases/acousticmodems``.
The :ned:`FixedAcousticModemRadio` example occupies the channel for
3.9 s per 32-byte service unit. The interval between the starts
of successive modem cycles is a separate setting. Knowing the
airtime alone tells us nothing about the chance of a decoding error.

**To study the probability of loss**, use :ned:`AcousticPerReceiver`
with :ned:`AcousticPerMedium`. For a replayed channel, see
:ned:`ImportedAcousticPerMedium`. Match the frame length, centre
frequency, bandwidth and profile ID to the PER table. Check whether
it expects the minimum or the mean SNIR over the frame. A short
burst of interference can lower the minimum much more than the mean.

Follow the :doc:`receiver validation guide
<../researchers-guide/validation>` or run ``SyntheticPer01`` in
``tests/validation/acoustic``. Read ``PER failures`` and ``PER attempts``
on ``receiver.receiver``. Run 0 (seed 42) gives 1,022 failures in 10,000
attempts. Signals rejected before an attempt, for example below
sensitivity, increment neither counter. Compare the :doc:`three synthetic
profiles </showcases/underwater/reception/doc/index>` before using your
own sea-trial table.

Can the modem still use the last report?
----------------------------------------

Run ``python3 showcases/acousticchannels/check_reception_end.py release``
from the activated project root. With ``policy = "receptionEnd"`` the
transmitter adds fast-frame airtime and ``oneWayDelayBound`` to the age
of the last successful measurement. The estimate expires at equality.
In ``EndEqual`` the measurement was made at 1.366666667 s.
At 3 s the sender considers a fast frame. Allow 0.150 s for
airtime and 0.066666667 s for travel. The predicted reception
ends at 3.216666667 s. Subtract the measurement time to get
**1.85 s of age**. That equals the lifetime, so the sender keeps
the robust mode. Adding one nanosecond to the lifetime in
``EndAbove`` admits the faster mode. Configure the
bound for your link. Its default of zero includes no propagation allowance.

To study unequal band powers run
``MODE=release tests/run-test tests/module/ImportedAcousticPer_1.test``.
Compare runs 7 and 8. The same average signal quality hides a deep fade in
the lower half of the band. With the synthetic ``twoBandBpsk`` profile the
predicted packet error probability rises from 0.199 to 0.623.


How much time does another exchange cost?
-----------------------------------------

Run ``python3 tests/maritime/acoustic_services.py --suite carp`` from
the ARDORA root after a release build. The Channel-aware Routing
Protocol asks nearby relays to advertise route quality. In
``DownstreamPulse``, the source hears relay A acknowledge the first
sample, but the buoy never gets it. Look for the missing acknowledgement
at relay A. Its next reply advertises a lower quality, so the source
chooses B. Compare control-packet airtime with the ``Dbr`` run.

The optional MIoT integration in ``showcases/maritimeiot`` compares
polling with CoAP Observe notifications. After building MIoT with its
SenML codec, run ``make check-miot``. In ``SenmlLoss`` and
``SenmlDelayed`` both runs repeat a lost notification. In the latter,
the sensor also waits 1.5 s before publishing the next sample. The buoy
receives the same number of bytes, but retains its earlier reading for
1.5 s longer. The trace preserves the measurement time.

In ``Blackout``, both subscription attempts fail, leaving no subscriber
when the link clears. In ``Reconnect``, the buoy asks again at 8 s and
receives 14 °C at 8.473 s. The measurement is already 3.473 s old.
With ``maxSampleAge`` set to 2 s, ``FreshOnly`` rejects it and keeps
the subscription open for the 13 °C update at 9.240 s.

Compare ``Reconnect`` with ``PacedReconnect`` in
``integrations/miot/experiments.ini``. With MIoT's default probe rate,
the new request waits until 26 s to leave the buoy. The faster probe
rate in ``Reconnect`` is a scenario choice. Resubscription and age
filtering are off by default. These examples connect frame timing to
application behavior, but require the stated integration to run.

Check your calculation
----------------------

A frame of 1,000 bits starts at 2 s, uses 500 bit/s and has a 0.2 s
preamble. The range is 300 m and sound speed is 1,500 m/s. When does
its last bit arrive? The frame occupies 2.2 s and its propagation delay
is 0.2 s. The last bit arrives at 4.4 s. This assumes a constant delay
across the frame and no access wait. Next, compare light in
:doc:`Chapter 18 <optical>`.

Which part of the link needs a closer look?
-------------------------------------------

.. _depth-dependent-sound-speed-ocean-currents-and-doppler:

:doc:`Relate depth, current and sound speed to the path <water-column>`.

.. _physics-of-underwater-acoustic-channels:
.. _where-did-the-power-go:

:doc:`Account for spreading and absorption along the path <acoustic-loss>`.

.. _what-else-does-the-hydrophone-hear:
.. _should-you-move-to-a-quieter-band:

:doc:`Compare the noise a hydrophone hears in different bands <ocean-noise>`.

.. _point-an-underwater-optical-link:
.. _how-much-light-enters-the-receiver:
.. _optical-links-in-ardora:

:doc:`Point an optical transmitter and calculate the received power <optical>`.

.. _which-channel-model-fits-your-experiment:
.. _modelling-a-moving-vehicle-in-ardora:

:doc:`Choose a model for a fixed or moving path <channel-models>`.
