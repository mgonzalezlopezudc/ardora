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
delays of 100, 100 and 120 ms respectively. Read the rows from
``sensor-a`` to ``buoy-b`` in ``data/synthetic-direct-path/links.csv``.
The first two departures use the snapshot at 0 s. The last uses the
one at 10 s, where the delay increases and the power gain halves.

**Moving endpoints.** Compare ``Analytical`` with ``Imported`` in
``showcases/acousticmobilereplay``. Both endpoints move 12 m east in
12 s, always 150 m apart. In ``Imported``, the snapshots at 0, 5 and
10 s all give the same 100 ms delay and 0.00004 power gain. This
example checks replay on moving tracks. You cannot tell from the
delays alone which snapshot the model used.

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

**How long does sound take?** Select :ned:`AcousticSspPropagation`
on the medium. Choose ``profile = "linear"`` for a constant gradient
in sound speed or ``profile = "munk"`` for a deep sound channel.
The Munk profile has its minimum at 1,300 m by default.

On a straight path, a short segment of length :math:`ds` takes
:math:`ds/c` seconds to cross. The model adds the contributions along
the path by approximating :math:`\int ds / c(z(s))` with eight
weighted samples. With a linear profile, ``refract = true`` and a
positive ``bottomDepth`` select a curved direct ray. The model rejects
a ray that would leave the water column or reach the lower speed limit.

**Where will the vehicle be?** :ned:`OceanCurrentMobility` adds the
water velocity to the vehicle's commanded velocity through water.
Set the surface components ``surfaceCurrentX`` and ``surfaceCurrentY``.
The surface contribution falls exponentially with depth. At one
``currentDecayDepth`` it is about 37% of its surface value. You can
also include deep flow and a tidal oscillation.

**How much does motion weaken reception?** In :ned:`AcousticPathLoss`,
set ``enableDopplerPenalty = true`` to model this loss. The default
is off. The model uses the magnitude of the radial velocity and the
configured ``propagationSpeed`` to estimate the frequency offset
:math:`\Delta f = f_c |v_{\text{rad}}| / c`. The fraction of signal
power retained is :math:`1 / (1 + (\Delta f / B_{\text{coh}})^2)`.
The tolerance :math:`B_{\text{coh}}` is ``dopplerCoherenceBandwidth``,
20 Hz by default.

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

Now let the logger move away from a fixed transmitter. Compare
``AnalyticMovingReplay`` and ``GeneratedMovingReplay`` in
``showcases/acousticmobilereplay/generated.ini``. Open ``links.csv``
in ``tests/module/data/acoustic-generated/moving/playback`` and
follow the rows from ``a`` to ``b``. Departures at 1, 6 and 11 s
have delays of **100.67, 103.81
and 106.19 ms**. Each departure coincides with a snapshot.

What would a departure at 7 s use? The replay holds the latest
snapshot, so it would still use 103.81 ms from 6 s. The logger
keeps moving between snapshots. Check the time limits and missing-link
policy in the dataset manifest before applying that rule to a new
track. Matching one delay does not validate gain or packet delivery.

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
sound alone. Finally, restore the window and replace the default
extinction coefficient of 0.10 per metre with 0.32 and then 0.34
per metre. The sensor spends about 4.45 J in each case. At 0.32
all three readings arrive, costing **1.48 J each**. At 0.34 the
two optical transmissions still draw power but only the acoustic
reading arrives. Its cost is **4.45 J**. In :doc:`Chapter 21 <sharing>`
we add a different cause of loss, a second sender.
