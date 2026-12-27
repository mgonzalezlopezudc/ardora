20. Measured channels and propagation models
============================================

.. image:: ../chapter-art/users-guide/channel-models.webp
   :class: chapter-art
   :width: 100%
   :alt: An oceanographer lowers a ring of sampling bottles over the side of a research vessel.

A channel file is evidence only when its origin, geometry and validity
are known. A solver output is a model prediction, while a sea-trial
measurement describes the conditions and instruments of that trial.
Both need a receiver model before they can predict packet delivery.

Which channel model fits your experiment?
-----------------------------------------

The channel and receiver answer different questions. A channel model
predicts the delay and strength of the arriving signal and the
surrounding noise. A receiver model uses that information to decide
whether a packet can be recovered. Their detail must be appropriate to
the same experiment.

An analytical channel is useful for isolating distance or frequency.
Imported data can represent a particular environment or path, subject
to the assumptions used to generate those data. For moving nodes, the
interval between channel snapshots also determines how closely replay
follows the motion.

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
:doc:`two boats <multipath>`. The direct path takes 100 ms and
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
Each row gives a transmitter, receiver, time and frequency, followed
by linear power gain, propagation delay and delay spread. Use ``endpointBindings`` to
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

Modelling the water column in ARDORA
------------------------------------

* **When can a reply arrive?** Begin with slant range and a constant
  speed. If depth matters, add travel times along the path through
  the measured or assumed profile.
* **Could a surface echo explain a later arrival?** Compare a direct
  path with one reflected path in :ned:`AcousticSspPropagation`. Each
  run chooses one path. Adding their received powers would lose the
  phase relationship in the :doc:`echo sketch <multipath>`.
* **How does a particular site affect the link?** The
  :doc:`BELLHOP exercise </showcases/underwater/bellhop/doc/index>`
  uses a ray model to prepare channel data. Inspect the first arrival,
  effective gain and spread of arrival times separately. A packet
  replay cannot tell you whether a particular equalizer could undo
  the interference.

The choice is a question of fidelity. A constant-speed direct path is
useful for isolating delay and access rules. A site-specific multipath
channel is useful when those assumptions could change the result, but
requires environmental inputs and still represents only the effects
included by its receiver model.

For a controlled comparison, run ``AnalyticFixedReplay`` and
``GeneratedFixedReplay`` with ``generated.ini`` in
``showcases/acousticmobilereplay``. Check the first arrival and the power gain separately.
The generated replay takes the earliest arrival for timing and
adds the individual ray powers. It discards relative phase.

Recall the :doc:`two-path calculation <multipath>`. There we added
pressures before calculating power, so an echo could cancel the direct
signal. In this replay a second ray contributes nonnegative power.
The delay can agree with the direct-path model even when the gain
differs. You cannot reconstruct a cancellation from the replay table.

The :doc:`modem example <ch-acoustic>` also uses a 150 m direct
path. Match the endpoints' depths as well as their separation
before comparing a surface reflection.

Modelling a moving vehicle in ARDORA
------------------------------------

The stationary comparison assumes still water and a constant
sound speed. A moving vehicle can change the travel time, the
relative frequency at the receiver and the geometry of the next
transmission. Add one effect at a time.

- **Sound-speed profiles** (:ned:`AcousticSspPropagation`): Set
  ``*.acousticMedium.propagation.typename = "AcousticSspPropagation"`` and
  select ``profile = "linear"`` (thermocline gradient ``soundSpeedGradient``)
  or ``profile = "munk"`` (deep sound channel with minimum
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



Check the replay
----------------

For an imported link record the ordered endpoint IDs, coordinate frame,
source sample time, interpolation, validity horizon and missing-link
policy. Check the first arrival and gain separately. A channel held
between snapshots is not a continuous measurement of motion. Compare
``Analytical`` and ``Imported`` in ``showcases/acousticmobilereplay``,
then change snapshot spacing and inspect the arrival times. Matching
one delay does not validate fading or packet error probability.

Part III practical work — What does one delivered reading cost?
---------------------------------------------------------------

In :doc:`Lab 1 </tutorials/maritime/doc/labs>`, predict the travel
time at 25 m and 3 km before reading the application delay. The
:doc:`explorer </tutorials/maritime/doc/explorer>` uses 12 kHz in
this exercise. Step 1 uses 11.52 kHz. A common sound speed lets
you compare travel times directly. Match frequencies and noise
settings before comparing signal margins.

In Step 3 the buoy receives a reading and sends it on to shore. Each
reading carries a source and sequence number. Count it once at shore
even if several copies arrive. Divide the sensor's energy over 18 s
by this count. If nothing arrives, leave the ratio undefined.

Start with the hybrid run, then close the optical window and use
sound alone. Finally, restore the window and increase optical
extinction from 0.32 to 0.34 per metre. The sensor still spends
about 4.45 J in either optical case. Why does the cost per delivery
triple? Check which two readings were sent by light. In :doc:`sharing`
we add a different cause of loss, a second sender.
