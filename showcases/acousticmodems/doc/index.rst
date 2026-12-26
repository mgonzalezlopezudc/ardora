Predicting delivery with a fixed-duration modem
===============================================

A 32-byte report takes 3.9 s to transmit and travels 300 m. Run the same
configuration with a different seed and you can lose the report. The
clocks, positions and packet size still agree. Check the value the
experiment draws at startup.

Each run draws one background noise power and offers one packet.
For a given power the receiver makes a threshold decision. Across
many runs the fraction delivered depends on how often the noise
falls below the limiting value. Predict that fraction, then check
the 192 trials on ARDORA's synthetic link.

.. figure:: delivery-sweep.png
   :align: center
   :alt: All quiet trials and 42 of 64 transition trials deliver. No noisy trial delivers.

   Delivery fractions with pointwise 95% Wilson intervals over
   64 seeds per configuration.

.. video:: acousticmodems-packets.mp4
   :width: 100%
   :align: center

``Quiet``, run 0. The recording extends the run to 37 s to show four modem
transmissions. Each lasts 3.9 s and the final bit arrives 4.1 s after
departure.

Predicting the delivery curve
-----------------------------

Begin by separating *emission duration* from *acoustic propagation delay*. A
packet whose transmission starts at :math:`t_0 = 1\text{ s}` and lasts
:math:`T_{\mathrm{tx}} = 3.9\text{ s}` finishes leaving the transducer at 4.9 s.
Its trailing edge then crosses 300 m of water at 1,500 m/s in
:math:`d / c = 300 / 1{,}500 = 0.2\text{ s}`, placing reception completion at

.. math::

   t_{\mathrm{end}} = t_0 + T_{\mathrm{tx}} + \frac{d}{c}
   = 1 + 3.9 + 0.2 = 5.1\text{ s}.

Even with continuous back-to-back transmissions and zero packet loss, sending
32 bytes every 3.9 s caps useful throughput at
(32 × 8) / 3.9 ≈ 66 bit/s. Bringing the receiver
closer trims the 0.2 s travel time, but leaves that 66 bit/s service ceiling
completely unchanged.

Next, predict the middle point of the delivery curve analytically. The threshold
receiver requires a signal-to-noise ratio above
:math:`\gamma_{\mathrm{th}} = 14\text{ dB}` (:math:`10^{14/10} \approx 25.1` in
linear units). With :math:`P_{\mathrm{rx}} = 173.23\text{ pW}` of received
signal power, the packet succeeds if and only if the background noise power
:math:`N` remains below the critical threshold

.. math::

   N_{\max} = \frac{P_{\mathrm{rx}}}{\gamma_{\mathrm{th}}}
   \approx \frac{173.23\text{ pW}}{25.12} \approx 6.896\text{ pW}.

The entire ``Quiet`` noise interval lies below 6.896 pW
(guaranteed delivery), while the entire ``Noisy`` interval lies above it
(guaranteed loss). In the ``Transition`` configuration, noise power is drawn
uniformly across [1, 10] pW, so the theoretical delivery
probability is the fraction of that interval below :math:`N_{\max}`:

.. math::

   P(\mathrm{delivery}) = \frac{6.896 - 1}{10 - 1} \approx 0.655.

Across 64 independent trials, that probability predicts roughly 42 successful
deliveries. The noise stays fixed throughout a run. Another packet in that run
would repeat the same outcome. To sample the distribution of noise powers, use
independent runs with different seeds.

The error bars are 95% Wilson intervals. With only 64 observations, even 64
successes leave room for a small failure probability. In ``Quiet`` we also
know the noise limits. The threshold calculation explains why every trial in
that range must succeed.

How the experiment isolates reception
-------------------------------------

The modem takes 3.9 s to send one fixed-size service unit. Even if a
status report fills only part of that unit, the transmission still takes
the full interval. Dividing the report length by a bitrate would miss this
constraint.

Open ``ModemTimingSweep.ned`` in ``showcases/acousticmodems``. The source
feeds :ned:`FixedModemTimingTx`. At the receiver,
:ned:`FixedAcousticModemRadio` passes decoded frames through a validity
filter to the sink. Count attempts at the sender and deliveries after the
filter. With one attempt per seed, each run contributes either 0 or 1 to
the delivery count.

The link uses a 1 µW transmitter centered at 11.52 kHz with a 4 kHz bandwidth,
and only the background noise distribution varies across configurations. Note
that drawing uniformly in linear picowatts assigns equal probability to equal
intervals of power; drawing uniformly in decibels instead would weight lower
noise values more heavily and alter the delivery fraction above.

Reproducing the 192 trials
--------------------------

From the showcase directory,
omit the run-number flag so each configuration executes all 64 seeded
repetitions:

.. code-block:: sh

   for c in Quiet Transition Noisy; do
       ardora -u Cmdenv -c "$c" || exit 1
   done
   opp_scavetool x results/*.sca -F CSV-R \
       -f 'name =~ "packets:count" OR name =~ "serviceAttempts:count" OR (module =~ **.backgroundNoise AND name =~ power)' \
       -o /tmp/modem-sweep.csv
   python3 summarize.py /tmp/modem-sweep.csv --plot /tmp/modem-sweep.png

Sort the ``Transition`` runs by the noise power drawn for each trial. Find the
last successful reception below 6.896 pW and the first failure above it. In
:ned:`ModemTimingSweep` the source makes one attempt per trial.
:ned:`FixedAcousticModemReceiver` applies the same threshold every time. The
fraction delivered over many trials describes how often the noise fell on the
quiet side of that boundary.

**Try a different population.** Keeping the receiver unchanged, raise the lower
bound of the transition noise interval from 1 to 5 pW. Only (6.896 − 5) / (10 − 5) ≈ 38% of the new interval falls below the
threshold. Each attempt still occupies the channel for 3.9 s. Try a fresh
sweep to check both predictions.

The radio uses documented aggregate timing while the acoustic link and decoding
threshold are synthetic. See the :download:`README <../README.md>` for the full
link budget, scope, and reproduction commands.
