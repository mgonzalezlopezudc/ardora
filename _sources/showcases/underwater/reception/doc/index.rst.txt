Does the packet receiver reproduce its error table?
===================================================

A receiver rejects some packets even though their power never
changes. How can you tell whether it is sampling the intended
packet error rate (PER)?

A threshold receiver makes the same decision at a fixed signal
quality. A table can instead give each eligible attempt a
probability of failure. In ARDORA, count the attempts that
actually reached the table, then compare the observed number
of losses with the range expected for each of three profiles.

In :ned:`AcousticPerValidation`, :ned:`AcousticPerReceiver` consults the table
for packets that reach its error decision. Start with the middle case. A
failure probability of 0.5 predicts about 5,000 failures in 10,000 attempts.
Check **how many decisions the receiver made** before interpreting the
observed 5,011 failures. A packet that never reaches the receiver cannot test
that probability.

.. figure:: reception.svg
   :width: 100%
   :alt: Out of 10,000 attempts the three tables give 1,022, 5,011 and 8,994 failures.

   Bars show the observed failure fractions with seed 42. Each vertical
   mark gives the configured probability. These profiles are synthetic.

.. video:: reception-packets.mp4
   :width: 100%
   :align: center

``SyntheticPer05``, run 0. The radio decodes frames 3 and 6 but fails on
frames 4 and 5. This short sequence illustrates individual outcomes, not
the error rate of the full run.

Starting at the correct denominator
-----------------------------------

Before a receiver can succeed or fail at decoding, it must first *attempt*
reception—a decision governed by receiver sensitivity, frequency tuning, and
radio operating state. Empirical PER profiles therefore specify a conditional
failure probability given an active reception attempt:

.. math::

   \mathrm{PER}(\mathrm{SNIR}) = P(\text{decoding error} \mid \text{reception attempt}).

Suppose 100 packets
arrive and the receiver attempts to decode 80. If eight attempts fail, the
measured PER is 8 / 80 = 0.10. Only 72 packets survive. With no further drops,
the application therefore sees a loss of 28 / 100 = 0.28.

.. figure:: attempt-counts.svg
   :width: 100%
   :alt: Out of 100 arrivals, 20 are excluded before decoding and eight attempts fail. The other 72 reach the application.

   In this example only the 80 packets in the middle box can test the error
   model. Count the other 20 when measuring total loss.

In general, an empirical PER table maps observed SNIR values to decoding-error
probabilities. The validation tables give the same failure probability at both
ends of the SNIR range. Raising the power within that range leaves the
probability unchanged. This lets you check the receiver’s decisions and random
sampling independently of a changing error curve.

.. literalinclude:: ../../../../tests/validation/acoustic/per01.csv
   :language: text

Running three controlled trials
-------------------------------

Use the :doc:`validation runner </doc/src/researchers-guide/validation>` or run the three
synthetic profiles from ``tests/validation/acoustic``. Each configuration sends
40-bit payloads every half second across a 150 m link at 400 bit/s; the profile
metadata specifies a 136-bit physical frame evaluated using the mean SNIR over
the entire reception window.

.. code-block:: sh

   for c in SyntheticPer01 SyntheticPer05 SyntheticPer09; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir=results/per
   done
   grep 'receiver.receiver "PER ' results/per/*.sca

Read the receiver statistics on the listening node. The transmitter also
exports receiver counters, but its attempt count is zero. The passive sink
sees only valid packets and cannot count the bit errors that prevented
delivery.

How close is close enough?
--------------------------

For n = 10,000 independent Bernoulli reception trials with failure
probability :math:`p`, the total number of failures follows a binomial
distribution with mean and standard deviation

.. math::

   \mu = n p, \qquad \sigma = \sqrt{n p (1 - p)}.

At p = 0.1, this yields µ = 1,000 and
:math:`\sigma = \sqrt{10{,}000 \times 0.1 \times 0.9} = 30`; the observed
1,022 failures sit less than one standard deviation above the mean. At
p = 0.5, the standard deviation is σ = 50 and the observed
deviation of 11 failures (5,011 versus 5,000) lies well within expected sampling
fluctuation.

Each bar in the figure comes from a single run using the same seed across all
three probability levels, confirming the receiver's sampling behavior across
low, moderate, and high error regimes. Characterizing a real hardware modem's
empirical PER curve, by contrast, requires independent measurements across
calibrated SNIR levels, frame lengths, and operating modes.

Following the consequence into JANUS
------------------------------------

A JANUS station that misses a reservation might transmit during the
reserved interval. Does the receiver's error decision reach the part
of the modem that decides when to reply? Use the seven cases in the
JANUS reception test to follow that decision. From the ARDORA root
with debug libraries built, run

.. code-block:: sh

   tests/run-test tests/protocol/janus/JanusPerReception.test

In ``tests/protocol/janus/JanusPerReception.test`` compare the receiver’s
decision with the application result. Case 0 delivers without a random draw.
Case 1 records a decoding error, one reply and no delivery. Case 2 makes one
random draw and delivers the frame. The test tracks replies separately because
decoding a JANUS reservation alters whether a station subsequently transmits.
Notice also that the JANUS profile specifies a 64-bit frame and minimum-SNIR
aggregation—reusing the 40-bit validation table without checking its metadata
would silently invalidate the experiment.
