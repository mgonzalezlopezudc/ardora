.. _ug:cha:acoustic:

Acoustic and optical links
==========================

.. image:: ../chapter-art/users-guide/ch-acoustic.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends sound through the water and aims a narrow beam of green light at a nearby underwater vehicle.

At 1 s the sensor starts sending a 72-byte reading. At 1.100 s the buoy,
150 m overhead, begins to hear it. At 2 s the buoy still can’t read it. The
sound got there on time. Most of the message was still leaving the sensor
when the first bit arrived.

**Time the last bit.** Then split the reading in two and count what the
modem has to send twice. How much energy does that extra time cost the
battery? Try the same job with light and check how long you can keep a
narrow beam pointed at the buoy.

Transmission time and propagation delay
---------------------------------------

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
   of water at 1,500 m/s. Both the leading and trailing edges shift by 100 ms,
   meaning a half-duplex sensor finishes transmitting before the buoy has
   finished receiving.

What does a second packet cost?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose the sensor splits its 72 bytes into two 36-byte reports.
The payload stays the same, but the sensor sends the 63 bytes of
headers and the preamble twice. Predict how much longer it transmits.

* One packet occupies the transmitter for 1.180 s.
* Each smaller packet takes (36 + 63) × 8 / 1,000 + 0.100 = 0.892 s.
  Two take 1.784 s, an extra **0.604 s**.

Physics of underwater acoustic channels
---------------------------------------

Where did the power go?
~~~~~~~~~~~~~~~~~~~~~~~~

Move the receiver twice as far away in open water. If the same acoustic
power crosses a sphere with twice the radius, it spreads over four
times the area. A receiver of fixed area collects a quarter as much,
a loss of about 6 dB, even before the water absorbs any energy.

1. **Geometric spreading** gives a loss of
   :math:`10 k \log_{10}(d/d_0)` dB relative to range :math:`d_0`.
   Spherical spreading uses :math:`k=2`. If boundaries confine the
   energy to a layer of fixed height, the idealized wavefront resembles
   a cylinder and :math:`k=1`. The intermediate value 1.5 is a modelling
   choice. Depth alone does not determine the exponent.
2. **Thorp absorption** converts sound energy into heat through chemical
   relaxation (boric acid and magnesium sulfate) and water viscosity. For
   frequency :math:`f` in kHz (above a few hundred hertz), Thorp's empirical
   formula gives the absorption coefficient :math:`\alpha(f)` in dB/km:

   .. math::

      \alpha(f) = \frac{0.11\,f^2}{1 + f^2}
                + \frac{44\,f^2}{4100 + f^2}
                + 2.75\times 10^{-4}\,f^2 + 0.003

   ARDORA measures **both** losses relative to :math:`d_0`.
   With distances in metres and :math:`d > d_0`, the model uses

   .. math::

      A_{\mathrm{dB}}(d,f) = 10 k \log_{10}(d/d_0)
                             + \alpha(f)\,(d-d_0)/1000.

   At or inside the reference distance the model returns zero loss.
   This convention avoids predicting unlimited gain at short range.

Try the :doc:`physics explorer </tutorials/maritime/doc/explorer>`
at 12 kHz over 1 km. With :math:`k=1.5` and a 1 m reference, spreading
costs 45 dB. Absorption adds about 1.645 dB/km over 999 m, giving
**46.64 dB** in total (46.6 dB on the display). Doubling the distance adds about 4.52 dB of
spreading and another 1.645 dB of absorption. Which term would you
expect to dominate after several more doublings?

What else does the hydrophone hear?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Ship engines, surface waves, turbulence and thermal motion contribute
noise. A Wenz-style spectrum describes how noise power is distributed
over frequency. Each source can dominate a different part of the band.
The curves below show pressure spectral density referenced to one
square micropascal per hertz. The signal power in a simulation may
instead be expressed in watts or dBm. Subtracting these numbers directly
would mix different physical quantities and bandwidths.

Follow the flat spectrum from :doc:`water-column` through
:ned:`AcousticBackgroundNoise`. A level of 60 dB relative to
1 µPa²/Hz corresponds to :math:`10^6\times 10^{-12}=10^{-6}` Pa²/Hz.
For a travelling plane wave, divide mean-square pressure by the
acoustic impedance of the water (density times sound speed) to get
intensity. The model uses 1,025 kg/m³ and 1,500 m/s and takes the
numerical result as its power density. Thus the example gives

.. math::

   N_0 = \frac{10^{-6}}{1025\times1500}
       \approx 6.50\times10^{-13}\ \mathrm{W/Hz}.

Integrating over 1,000 Hz gives about 0.650 nW, or **−61.9 dBm**.
The conversion implicitly uses a unit area. Predicting electrical
power at a real hydrophone would also require its response and the
receiver electronics. The actual noise model sums the components in
linear units in 10 Hz bins, so the spectrum can vary across the band.

With other transmitters active, include their in-band interference
too. Divide wanted power by the sum of noise and interference powers
to obtain the signal-to-noise-and-interference ratio (SNIR),
:math:`S/(N+I)`.

Which ratio would you use if absorption varies across the band?
Averaging the ratio in each frequency slice can give a different
answer from dividing two integrated powers. Work through the
:doc:`two-slice example </showcases/acoustic/doc/index>` to see
why the mean can improve while the weakest slice gets worse.

.. figure:: maritime/acoustic-physics-curves.svg
   :width: 100%
   :align: center
   :alt: Left: Thorp acoustic absorption coefficient in dB/km versus frequency, highlighting the JANUS and 45 kHz bands. Right: Wenz ambient noise spectral density for calm and rough seas.

   Compare the shaded bands on the left. Moving to a higher carrier
   can increase absorption even where ambient noise falls on the right.
   Read the two plots together before choosing a carrier. The full
   curves illustrate the equations beyond the explorer's selectable band.

.. _ug:acoustic:carrier:

Should you move to a quieter band?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A designer offers two equally powerful modems, one at 12 kHz and
one at 25 kHz. Which gives more signal above the noise? Set both
to 10 W in the :ref:`acoustic calculator <maritime-explorer-acoustic>`.
Keep its 4 kHz bandwidth, wind speed of 5 m/s, shipping activity
of 0.5 and spreading factor of 1.5.

* **Listen with both modems.** The 12 kHz band contains −71.12 dBm of
  noise. The 25 kHz band contains −77.27 dBm. At equal received power,
  25 kHz would give you **6.15 dB more** signal-to-noise ratio (SNR).
* **Now send the same power.** The 12 kHz carrier loses 1.645 dB/km to
  absorption. The 25 kHz carrier loses 6.105 dB/km. Every kilometre
  costs the higher carrier an **extra 4.46 dB**. Both signals suffer
  the same spreading loss at the same distance, so it cancels when
  you take their difference.

.. figure:: maritime/carrier-choice.svg
   :width: 690px
   :alt: At one kilometre the SNR at 25 kHz is 1.70 dB higher. The two bands tie at 1.38 km. At two kilometres the SNR at 12 kHz is 2.76 dB higher.

   Read the vertical axis as SNR at 25 kHz minus SNR at 12 kHz.
   Crossing zero means the receivers have equal SNR. Both can still
   hear a strong signal there.

Divide 6.15 dB by 4.46 dB/km. About **1.38 km** beyond the 1 m
reference, absorption has used up the entire advantage. Try both
carriers at 1 km and 2 km. At the shorter range you should see
66.2 dB at 25 kHz and 64.5 dB at 12 kHz. At the longer range the
order reverses.

This calculation uses absorption at the centre of each band and
integrates noise across it. Changing wind, bandwidth, transducer
response or available transmit power can move the crossing. An
SNR comparison alone says nothing about which modem can carry
more bits per second.

Point an underwater optical link
--------------------------------

A fast optical transmitter can finish a transfer before a vehicle moves
out of view. But spending energy on a burst that misses the receiver
can erase that advantage. Compare joules per **delivered** reading over
the same observation period and include any waiting and retries.

A vehicle is 10 m from a sensor and the optical receiver reports
nothing. Check two things before increasing transmit power. How much
light survives the trip through the water? Is the receiver facing
the source?

The Beer–Lambert law describes the first effect. The extinction
coefficient :math:`c` combines absorption and scattering. Here
:math:`c` is measured in inverse meters and :math:`d` is the distance
in meters.

.. math::

   P_{\text{rx}}(d) \propto P_{\text{tx}}\,e^{-c d}
   \quad\Longleftrightarrow\quad
   L_{\text{ext,dB}}(d) = 10\log_{10}\!\left(e^{c d}\right) \approx 4.343\,c\,d

Try two values at 10 m. With c = 0.15 m⁻¹,
extinction costs about 6.5 dB. With c = 1.2 m⁻¹,
it costs about 52.1 dB. These examples isolate water clarity. They
exclude the effect of beam spread and receiver orientation.

.. figure:: maritime/optical-attenuation.svg
   :width: 100%
   :alt: Beer-Lambert extinction loss in decibels versus distance for pure ocean, clear ocean, coastal, and turbid harbor water.

   Pick a loss budget on the vertical axis and follow it horizontally.
   Where it meets each curve, read the corresponding distance below.
   The curves isolate extinction. Beam spreading further reduces the
   range for a given receiver. The water types label example
   coefficients. Measure the local value for a site study.

Now check alignment. At an axial distance :math:`d` along the beam,
a transmitter with half-angle :math:`\theta` illuminates a circle
of radius :math:`r = d\tan\theta` in the plane perpendicular to the beam.

.. figure:: maritime/beam.svg
   :width: 100%
   :alt: A receiver inside the transmitter beam can still face away from the source.

   Imagine rotating the receiver in place. It stays inside the beam
   but can turn far enough to lose sight of the source. The receiver's
   acceptance cone is its **field of view**.

At 10 m along the axis, a 20° half-angle gives a beam radius of
:math:`10\tan 20^\circ\approx 3.64` m. A receiver displaced 5 m
sideways is outside this fixed beam. More power cannot correct the
pointing error. Widening the beam can, at a price. The same watts
now illuminate more water.

How much light enters the receiver?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Put the receiver back on the axis and aim it at the source. Picture
a sphere of radius :math:`d` around the transmitter. The beam lights
a cap on this sphere. Its area is :math:`\Omega d^2`, where the
**solid angle** :math:`\Omega=2\pi(1-\cos\theta)` measures how much
of the surrounding sky the cone covers, in steradians. This area
describes the spreading of power with range. The flat circle in the
previous calculation helped us test whether the receiver was inside
the beam.

For a uniform beam and a small, directly facing aperture of area
:math:`A`, the receiver collects a fraction :math:`A/(\Omega d^2)`
of the surviving power. In the far field used here,

.. math::

   P_{\text{rx}} = P_{\text{tx}}\,\frac{A}{\Omega d^2}\,e^{-cd}.

Try the :ref:`optical calculator <maritime-explorer-optical>` with
the settings from Step 3 of the tutorial. A 20° half-angle gives
0.379 steradians. At 10 m the beam covers 37.9 m² on the sphere.
The 0.01 m² aperture collects about 264 µW from a 1 W source before
extinction. Which of the following links clears a 10 µW threshold?

* At 0.32 m⁻¹ multiply by :math:`e^{-3.2}` to get **10.76 µW**.
* At 0.34 m⁻¹ multiply by :math:`e^{-3.4}` to get **8.81 µW**.

A change of less than 1 dB takes the second signal below threshold.
In :doc:`Lab 1 </tutorials/maritime/doc/labs>` two readings use
light and one uses sound. Predict which one still reaches shore.

Depth-dependent sound speed, ocean currents, and Doppler
--------------------------------------------------------

The :doc:`water column <water-column>` can contain a **thermocline**,
a layer in which temperature changes rapidly with depth. A decrease
in temperature can slow the sound. At greater depth, rising pressure
can increase its speed again. See
`NOAA's explanation of the ocean sound channel
<https://oceanservice.noaa.gov/facts/sound.html>`_.

A straight-path timing model answers a narrower question. If half a path
crosses slower water and half crosses faster water, add the two travel
times. Averaging the speeds first would give too little weight to the
time spent in slower water. Integrating reciprocal speed along the
straight segment follows this principle without tracing bent rays.

Now let a current carry the receiver towards the source. It meets
successive wave crests a little sooner, so the frequency it hears
increases. This **Doppler shift** depends on the component of velocity
along the line between the two nodes. At 12 kHz a closing speed of
2.5 m/s in water with a sound speed of 1,500 m/s gives a shift of
about :math:`12{,}000 \times 2.5/1{,}500 = 20` Hz. A receiver moving
sideways at the same speed has zero shift at that instant.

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

   Start with the vertical acoustic path in A. In B the vehicle
   approaches within 10 m of the sensor. In C the vehicle changes
   depth and speed. Only the first two links have fixed geometry.

Two hosts on one medium
~~~~~~~~~~~~~~~~~~~~~~~

Run ``PointToPoint`` in ``examples/acousticnetwork``. Run 0 uses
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
together. Two fewer bytes save 16 ms. Listening before transmitting
can cost much more than that. Measure how long a packet waits to
start separately from its time on the channel.

If you reduce the bit rate or increase the payload, check that
``mediumLimitCache.maxTransmissionDuration`` still covers the
longest frame.

Measuring the cost of the second preamble
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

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

Which channel model fits your experiment?
-----------------------------------------

Start with an analytical model if you want to isolate distance or
frequency. Use imported data if your question depends on a particular
path through the water. For moving nodes, check how often those data
change as the nodes move.

**Analytical path** (:ned:`AcousticPathLoss`). Combines geometric spreading
with Thorp absorption along the direct line-of-sight path. For example, with
``referenceDistance = 1m`` and ``spreadingFactor = 1.5``, increasing range from
10 m to 100 m adds :math:`1.5 \times 10\log_{10}(10) = 15\text{ dB}` of
spreading loss plus Thorp absorption over the extra 90 m. Because Thorp's
approximation is empirical, keep carrier frequencies above a few hundred hertz.
Start in ``showcases/acoustic`` and inspect two controlled pairs:

* Compare ``FixedNoise`` with ``AmbientNoise`` to switch between flat
  background noise and a wind/shipping Wenz spectrum.
* Compare ``CenterFrequency`` with ``FrequencyResolved`` to see the difference
  between evaluating absorption at a single center frequency versus integrating
  across narrow sub-bands over a 4.16 kHz passband. Because the dimensional
  analog model integrates signal, interference, and noise in linear watts over
  time and frequency, always compare within each matched pair (the two pairs
  use different ranges and powers).

**Can the model reproduce the echo?** Return to the
:doc:`two boats <water-column>`. The direct path takes 100 ms and
the surface reflection takes 100.885 ms. A receiver expecting only
one arrival needs a rule for choosing between them.

To isolate one reflection in :ned:`AcousticSspPropagation`, use a
constant sound speed, set ``bottomDepth`` and choose ``reflection``
as ``"surface"`` or ``"bottom"`` with :ned:`AcousticPathLoss`.
This replaces the direct path. The :ref:`echo calculator
<maritime-explorer-echo>` superposes two arrivals. This setting
produces only the selected one.

**Imported stationary channels.** To replay a changing channel between
fixed nodes, run ``TimeIndexedChannel`` in ``examples/acousticchannels``.
The file gives complex gain and propagation delay for each ordered pair of
endpoints at specific times and frequencies. Use ``endpointBindings`` to
match every endpoint ID to an INET radio module, including silent
receivers. In ``TimeIndexedChannel``, departures at 1, 6 and 11 s have
delays of 100, 100 and 120 ms respectively. Check which snapshot the model
used before tuning transmit power.

**Moving endpoints.** Compare ``Analytical`` with ``Imported`` in
``showcases/acousticmobilereplay``. A channel snapshot gives the delay and
gain at one instant. The replay holds them constant until the next snapshot,
even as the nodes move. Shorten the gap between snapshots and check whether
your result changes.

**Ray tracing.** BELLHOP calculates the paths sound can follow through water.
Run ``GeneratedMovingReplay`` from ``generated.ini`` with the matching
trajectories. The :doc:`BELLHOP showcase
</showcases/underwater/bellhop/doc/index>` supplies data for two endpoints and
an optional script to regenerate them. The earliest arrival sets the packet
delay. The delay spread describes how widely the echoes are separated in time.
ARDORA uses this summary without synthesising a modem waveform for each ray.

Choose a reception model
------------------------

Match the receiver model to the question your simulation asks:

.. figure:: maritime/acoustic-model-selection.svg
   :width: 100%
   :align: center
   :alt: Two-column selection diagram pairing analytical, imported stationary, and mobile/BELLHOP channel models with dimensional threshold, fixed modem timing, and sampled PER reception models.

   How ARDORA composes underwater acoustic experiments: pick a channel model
   for gain, delay, and noise (left), then pair it with the reception model
   that matches your study's fidelity needs (right).

* **Sensitivity and interference studies:** Use the dimensional threshold
  receiver (``AcousticThreshold``). Before tuning SNIR thresholds, verify that
  the transmitted signal band actually overlaps the receiver's listening band.
* **Fixed modem timing studies:** Run
  ``Quiet`` in ``showcases/acousticmodems``. The 32-byte modem service occupies
  3.9 s on the channel, while the cycle initiation interval sits outside that
  packet duration. A timing model alone isolates latency and scheduling; it
  makes no claim about bit-error probability.
* **Sampled packet error rates (PER):** Use ``AcousticPer`` with a matched
  profile and empirical or synthetic PER lookup table, or use
  ``AcousticChannelImportPer`` (:ned:`ImportedAcousticPerMedium`) to combine
  imported channels with table-driven PER sampling. Always verify that frame
  length, center frequency, bandwidth, profile ID, and the chosen SNIR
  statistic (frame-mean vs. frame-minimum SNIR) match the table's definition.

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
In ``EndEqual`` it expires at 1.85 s, so the second frame stays robust.
One extra nanosecond in ``EndAbove`` admits the faster mode. Configure the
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
Protocol (CARP) asks nearby relays to advertise their route quality.
In ``DownstreamPulse``, the source hears relay A acknowledge the
first sample. The buoy never gets it. Look for the missing
acknowledgement **at relay A**. Its next reply advertises a lower
quality, so the source chooses B. Compare the time spent sending
control packets with the depth-based forwarding run ``Dbr``.

To isolate the cost of asking for a measurement, use the direct
150 m link in ``showcases/maritimeiot``. The optional MIoT integration
lets the buoy poll every three seconds or register once for CoAP
Observe notifications. After building MIoT with its SenML codec,
run ``make check-miot``. Compare ``SenmlLoss`` and ``SenmlDelayed``.
Both runs repeat a lost notification. In the second, the sensor
also waits 1.5 s before publishing the next sample. The buoy sees
the same number of bytes, but keeps its previous reading for
1.5 s longer. The trace preserves the original measurement time.

What happens when the buoy misses the subscription itself?
In ``Blackout``, both attempts to reach the sensor fail. With no
subscriber on record, the sensor sends nothing when the link clears.
In ``Reconnect``, the buoy asks again at 8 s. It receives 14 °C at
8.473 s. The measurement is already 3.473 s old. Setting
``maxSampleAge`` to 2 s in ``FreshOnly`` rejects it and leaves the
subscription open for the 13 °C update at 9.240 s.

Compare ``Reconnect`` with ``PacedReconnect`` in
``integrations/miot/experiments.ini``. Look at the times when the buoy
starts a request and when it sends a packet. At MIoT's default probe
rate, the new request waits until 26 s to leave the buoy. By then the
sensor can only report the last sample. The faster probe rate in
``Reconnect`` is a scenario choice. Both resubscription and age
filtering are off by default.

Optical links in ARDORA
-----------------------

:ned:`OpticalPathLoss` models the direct beam we used to calculate
the power at the 10 m receiver. It also accounts for
the projected area when the receiver tilts. Outside the permitted
far field the model rejects the geometry. A zero there tells you
the calculation is out of range, even if a real receiver at close
quarters could detect light. For an optical link alone, run ``Survey``
in ``examples/underwateroptical``. To compare energy use, try
``OpticalBearer`` and ``AcousticBearer`` in ``showcases/underwateroptical``.

.. figure:: maritime/qtenv-underwateroptical.png
   :width: 78%
   :alt: Qtenv canvas of the underwater optical survey showcase showing the optical and acoustic network setup.

   Qtenv shows ``OpticalBearer`` in ``showcases/underwateroptical``.
   Attach acoustic and optical interfaces to separate radio media. Check
   the routing table to see which link carried the UDP packet.

Modelling a moving vehicle in ARDORA
------------------------------------

The stationary comparison assumes still water and a constant
sound speed. A moving vehicle can change the travel time, the
relative frequency at the receiver and the geometry of the next
transmission. Add one effect at a time.

- **Sound-speed profiles** (:ned:`AcousticSspPropagation`): Set
  ``*.acousticMedium.propagation.typename = "AcousticSspPropagation"`` and
  select ``profile = "linear"`` (thermocline gradient ``soundSpeedGradient``)
  or ``profile = "munk"`` (canonical deep-ocean SOFAR channel with minimum
  sound speed at ``munkAxisDepth = 1300m``). Slant-path travel time is computed
  via 8-point Gauss-Legendre slowness integration :math:`\int ds / c(z(s))`.
  With a linear profile, ``refract = true`` and a positive ``bottomDepth``
  select a curved direct ray. The model rejects a ray that would leave
  the water column or reach the sound speed clamp.
- **Depth-stratified ocean currents** (:ned:`OceanCurrentMobility`): Combines
  commanded AUV propulsion with an exponentially decaying surface current
  (``surfaceCurrentX/Y``, ``currentDecayDepth``), deep background flow, and
  optional semidiurnal tidal oscillation.
- **Acoustic Doppler SNR penalty** (:ned:`AcousticPathLoss`): Enable
  ``enableDopplerPenalty = true`` (default ``false``) to apply a Lorentzian
  carrier-offset attenuation :math:`1 / (1 + (\Delta f / B_{\text{coh}})^2)`
  driven by the relative radial velocity between transmitter and receiver
  (:math:`\Delta f = f_c |v_{\text{rad}}| / c`, with ``dopplerCoherenceBandwidth``
  defaulting to ``20Hz``).

.. figure:: maritime/ssp-current-doppler.svg
   :width: 100%
   :align: center
   :alt: Sound speed can have a minimum at depth, current decays with depth and the same radial speed produces more loss at a higher carrier.

   In A, read across at a fixed depth to compare speeds. In B, follow
   one current down through the water. In C, hold the closing speed
   fixed. The higher carrier shifts farther in hertz and incurs a
   larger loss under the assumed receiver model.

Explore these formulas interactively in Section 6 of the
:doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
or run the :doc:`AUV Data-Mule Swarm showcase </showcases/maritimeswarm/doc/index>`.

.. tip:: Separate motion across the beam from motion along the path

   Put the 20 Hz shift from the moving receiver calculation into
   the loss formula. With a 20 Hz scale, the penalty halves the power
   (about 3 dB). Motion perpendicular to the line of sight gives
   zero instantaneous radial shift but can carry a vehicle out of
   an optical beam. The Doppler penalty approximates a power loss.
   It does not resample a waveform.

Put a second sender on the same link in :doc:`sharing`. Mark the first and
last bits at the receiver for each frame. Can the second sender get there
first?
