.. _ug:cha:acoustic:

Acoustic and optical links
==========================

A sensor starts sending at 1 s. The buoy is 150 m above it. At a sound
speed of 1,500 m/s, the first bit takes 0.100 s to reach the buoy.
When can the buoy read the whole packet?

In this example, the 1,000 bit/s modem takes **1.180 s** to send a
72-byte UDP payload with its headers, framing and preamble. The first
bit arrives at 1.100 s and the last at **2.280 s**. Each bit travels
for the same 0.100 s, so you add that delay only once.

Try varying one quantity at a time. Moving the buoy changes the travel
time. Changing the bit rate changes how long the transmitter is busy.
For a short link, you can also try a blue-green optical beam. Check
whether the receiver lies inside the beam and how much light reaches it.

.. figure:: maritime/acoustic-optical-scenario.svg
   :width: 100%
   :align: center
   :alt: Three physical link scenarios: a 150 m seabed-to-buoy acoustic path, a 10 m aligned blue-green optical beam with 20 degree half-angle, and a moving AUV experiencing sound-speed profiles, ocean currents, and Doppler shift.

   The three physical-link scenarios used in this chapter: a 150 m acoustic
   seabed-to-buoy hop (A), a 10 m directional blue-green optical link (B), and
   a moving AUV under depth-varying sound speed, currents, and Doppler (C).

**How this chapter is organized.** First, assemble a point-to-point acoustic
link and account for framing airtime and battery cost. Next, review Thorp
absorption and Wenz ambient noise, choose between analytical, imported, and
BELLHOP channel models, and pair them with a threshold, fixed-modem, or PER
receiver. Finally, contrast acoustics with short-range blue-green optics and
add opt-in ocean-environment refinements (sound-speed profiles, currents, and
Doppler).

.. figure:: maritime/airtime.svg
   :width: 100%
   :alt: A 1.18 s transmission starts at 1 s. The receiver sees the same interval 100 ms later.

   Transmission time vs. propagation delay for a 72-byte UDP report over 150 m
   of water at 1,500 m/s. Both the leading and trailing edges shift by 100 ms,
   meaning a half-duplex sensor finishes transmitting before the buoy has
   finished receiving.

Assemble a packet-level acoustic link
-------------------------------------

Run ``PointToPoint`` in ``examples/acousticnetwork``. Run 0 uses
:ned:`AcousticInterface` (immediate transmit), while run 1 switches to
:ned:`AcousticCsmaInterface` (carrier-sense access). Both hosts need compatible
radio parameters, a shared :ned:`AcousticRadioMedium`, and IPv4 routes (the
example uses global ARP to isolate the data exchange from address-resolution
chatter).

The snippet below configures a **pair of hosts**, each with a single acoustic
interface, matching the point-to-point topology:

.. code-block:: ini

   **.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 1000bps
   **.wlan[0].centerFrequency = 11520Hz
   **.wlan[0].bandwidth = 4160Hz
   *.radioMedium.propagation.propagationSpeed = 1500mps
   *.radioMedium.mediumLimitCache.maxTransmissionDuration = 4s
   *.radioMedium.backgroundNoise.power = -100dBm

Why does a 72-byte payload take more than a second to send at
1,000 bit/s? The modem also sends 8 bytes of UDP header, 20 of IPv4,
23 of acoustic MAC and 12 of physical header. That adds **63 bytes**
to every packet in this example.

The complete frame carries 135 × 8 = 1,080 bits. Sending those bits
takes 1.080 s. The preamble takes another 0.100 s, bringing the total
to **1.180 s**. If you reduce the bit rate or increase the payload,
check that ``mediumLimitCache.maxTransmissionDuration`` still covers
the longest frame.

What does a second packet cost?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose the sensor splits its 72 bytes into two 36-byte reports.
The payload stays the same, but the sensor sends the 63 bytes of
headers and the preamble twice. Predict how much longer it transmits.

* One packet occupies the transmitter for 1.180 s.
* Each smaller packet takes (36 + 63) × 8 / 1,000 + 0.100 = 0.892 s.
  Two take 1.784 s, an extra **0.604 s**.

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

   Framing overhead explains why small underwater packets are expensive:
   sending two 36-byte reports carries the exact same 72 bytes of user data as
   one report, yet pays the 0.100 s preamble and 63 bytes of protocol headers
   twice (+0.604 s on the channel, +0.5436 J of battery).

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

Physics of underwater acoustic channels
---------------------------------------

An underwater acoustic link budget balances two sources of attenuation against
a strongly frequency-dependent noise floor:

1. **Geometric spreading loss** distributes acoustic energy over an expanding
   wavefront. With reference distance :math:`d_0` and spreading factor
   :math:`k` (k = 1 cylindrical in shallow water, k = 2
   spherical in deep water, and k = 1.5 for practical coastal
   spreading), spreading loss in decibels is
   :math:`k \cdot 10\log_{10}(d / d_0)`.
2. **Thorp absorption** converts sound energy into heat through chemical
   relaxation (boric acid and magnesium sulfate) and water viscosity. For
   frequency :math:`f` in kHz (above a few hundred hertz), Thorp's empirical
   formula gives the absorption coefficient :math:`\alpha(f)` in dB/km:

   .. math::

      \alpha(f) = \frac{0.11\,f^2}{1 + f^2}
                + \frac{44\,f^2}{4100 + f^2}
                + 2.75\times 10^{-4}\,f^2 + 0.003

   Combining both effects yields the total path loss at range :math:`d` (in
   meters, with :math:`d_{\text{km}} = d / 1000`):

   .. math::

      A_{\text{dB}}(d, f) = k \cdot 10\log_{10}\!\left(\frac{d}{d_0}\right)
                          + \alpha(f)\,d_{\text{km}}

3. **Wenz ambient noise** sums four physical noise sources whose spectral
   densities dominate different frequency bands: ocean turbulence (below 10 Hz),
   distant shipping (10–100 Hz), wind-driven surface waves (100 Hz–100 kHz),
   and thermal molecular agitation (above 100 kHz).

.. figure:: maritime/acoustic-physics-curves.svg
   :width: 100%
   :align: center
   :alt: Left: Thorp acoustic absorption coefficient in dB/km versus frequency, highlighting the JANUS and 45 kHz bands. Right: Wenz ambient noise spectral density for calm and rough seas.

   The left plot shows how Thorp absorption rises steeply with frequency.
   A wide band near 45 kHz can experience noticeably different
   attenuation at its lower and upper edges. The right plot shows how Wenz ambient noise
   falls with frequency across the acoustic communication band until thermal
   noise takes over above ~100 kHz.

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

**Imported stationary channels.** To replay a changing channel between
fixed nodes, run ``TimeIndexedChannel`` in
``examples/acousticchannels``. An imported channel file maps ordered endpoint
pairs to complex gain and propagation delay across specified timestamps and
frequencies. Use ``endpointBindings`` to bind dataset IDs to INET radio
modules—making sure to bind *every* endpoint, including silent receivers. In
``TimeIndexedChannel``, departures at 1, 6, and 11 s experience delays of 100,
100, and 120 ms respectively; always check which time snapshot was selected
before tuning transmit power.

**Moving endpoints and BELLHOP ray tracing.** Compare ``Analytical`` with ``Imported``
in ``showcases/acousticmobilereplay``. For a solver-generated comparison, run
``GeneratedMovingReplay`` from ``generated.ini`` with its matching trajectory
files. Remember that a held channel snapshot remains constant between table
timestamps even while nodes keep moving—shorten the snapshot interval to verify
that temporal quantization does not skew your results. The :doc:`BELLHOP
showcase </showcases/underwater/bellhop/doc/index>` supplies a prepared
two-endpoint ray-tracing dataset and an optional regeneration script; the first
arrival determines packet transit time, while recorded delay spread summarizes
multipath dispersion (replay does not synthesize time-domain modem waveforms
from individual eigenrays).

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

Follow the :doc:`receiver validation guide <../researchers-guide/validation>` or run
``SyntheticPer01`` in ``tests/validation/acoustic``. Dividing ``PER failures``
by ``PER attempts`` on ``receiver.receiver`` in run 0 (seed 42) yields 1,022
failures out of 10,000 attempts—note that signals rejected earlier (for
instance, below sensitivity) increment neither counter. Review the :doc:`three
synthetic profiles </showcases/underwater/reception/doc/index>` before
plugging in your own sea-trial table.

Point an underwater optical link
--------------------------------

When an AUV or moored sensor closes to within tens of meters of a buoy or dock
in clear water, blue-green light trades acoustic omnidirectionality for megabit
rates and far lower energy per bit—provided both transceivers stay pointed at
each other.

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

   Beer–Lambert optical extinction loss versus range across four canonical water
   types. Beyond a few tens of meters—or a few meters in turbid water—optical
   loss overtakes any practical link margin.

Now check alignment. At an axial distance :math:`d` along the beam,
a transmitter with half-angle :math:`\theta` illuminates a circle
of radius :math:`r = d\tan\theta` in the plane perpendicular to the beam.

.. figure:: maritime/beam.svg
   :width: 100%
   :alt: A receiver inside the transmitter beam can still face away from the source.

   Optical link alignment requires *two* simultaneous geometric checks: the
   receiver aperture must lie inside the transmitter's beam cone, and the
   arriving ray must fall within the receiver's field-of-view (FoV) cone.

At d = 10 m with a half-angle of θ = 20°, the
beam radius is :math:`10 \tan 20^\circ \approx 3.64\text{ m}`. A receiver
offset by 5 m sideways falls completely outside the cone—no amount of extra
transmit power can rescue a missed alignment. Once both orientations align,
verify receiver aperture area, extinction coefficient, and sensitivity.

:ned:`OpticalPathLoss` models the direct beam. :ned:`OpticalRadio` handles
transmission and reception in :ned:`OpticalInterface`. Start with ``Survey``
in ``examples/underwateroptical``, or compare the matched ``OpticalBearer`` and
``AcousticBearer`` pair in ``showcases/underwateroptical``.

.. figure:: maritime/qtenv-underwateroptical.png
   :width: 78%
   :alt: Qtenv canvas of the underwater optical survey showcase showing the optical and acoustic network setup.

   ``OpticalBearer`` in ``showcases/underwateroptical`` opened in Qtenv. When a
   node carries both acoustic and optical interfaces, always attach them to
   separate radio media and inspect the routing table—otherwise a successful
   UDP packet might have silently crossed the other bearer.

Depth-dependent sound speed, ocean currents, and Doppler
--------------------------------------------------------

The acoustic configurations above assumed still water and a constant
1,500 m/s sound speed. When vertical depth differences span hundreds of meters
or an AUV moves rapidly relative to a mooring, ARDORA provides three opt-in
environmental refinements for mobile underwater missions:

- **Sound-speed profiles** (:ned:`AcousticSspPropagation`): Set
  ``*.acousticMedium.propagation.typename = "AcousticSspPropagation"`` and
  select ``profile = "linear"`` (thermocline gradient ``soundSpeedGradient``)
  or ``profile = "munk"`` (canonical deep-ocean SOFAR channel with minimum
  sound speed at ``munkAxisDepth = 1300m``). Slant-path travel time is computed
  via 8-point Gauss-Legendre slowness integration :math:`\int ds / c(z(s))`.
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

   Environmental refinements for mobile underwater missions: (A) constant,
   linear thermocline, and canonical Munk SOFAR sound-speed profiles,
   (B) depth-stratified Ekman ocean current decay, and (C) acoustic Doppler
   SNR penalty versus radial closing speed at 12 kHz and 25 kHz.

Explore these formulas interactively in Section 6 of the
:doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
or run the :doc:`AUV Data-Mule Swarm showcase </showcases/maritimeswarm/doc/index>`.

.. tip:: Rule of Thumb — Choosing Acoustic vs. Optical Bearers

   Use **blue-green optics** (:ned:`OpticalInterface`) whenever an AUV or sensor
   can close to within 5–30 m in clear water (c ≤ 0.15 m⁻¹)
   with aligned beams—it delivers megabit rates at less than half the sensor
   energy per observation. Fall back to **acoustics** (:ned:`AcousticInterface`)
   for omnidirectional coverage, turbid coastal water, or ranges beyond ~50 m,
   and always bind optical and acoustic interfaces to *separate* radio media.

Continue with :doc:`ch-underwater` for underwater mobility, multi-node channel
access, and routing, or jump to :doc:`ch-janus` for the standardized NATO JANUS
signaling service.
