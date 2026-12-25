How does bandwidth change an acoustic link budget?
==================================================

The receiver reports a better average signal-to-noise ratio (SNR).
Can a modem that depends on the weakest part of the band now have
more trouble decoding the packet?

Water absorbs different frequencies at different rates. A number
calculated at the centre of the band can hide both a strong lower
edge and a weak upper edge. These two ARDORA comparisons separate
what the ocean removes from what background noise adds.

First listen at 12 kHz over a kilometre and change only the background
noise. Then move to a separate experiment at 45 kHz over 10 km. Keep
the noise fixed and let absorption vary across the signal. Each run
sends one packet. Predict which part of the band will set the minimum
before looking at the results.

.. video:: acoustic-packets.mp4
   :width: 100%
   :align: center

``AmbientNoise``, run 0. Four frames leave 100 s apart. Compare the 1.1 s
transmission with the 667 ms travel time. The recording extends the run to
304 s.

Why bandwidth matters
---------------------

A hydrophone captures the desired signal together with ambient background noise
and any competing transmissions. Writing their in-band received powers in watts
as :math:`S`, :math:`N`, and :math:`I`, respectively, the
signal-to-noise-and-interference ratio (SNIR) is

.. math::

   \mathrm{SNIR} = \frac{S}{N + I}, \qquad
   \mathrm{SNIR}_{\mathrm{dB}} = 10 \log_{10}\!\left(\frac{S}{N + I}\right).

Powers must always be summed in linear units (watts) before converting the ratio
to decibels. Because only one transmitter is active in this experiment,
I = 0.

Ambient ocean noise is specified as a power spectral density (PSD),
:math:`S_N(f)`, measured in watts per hertz. The total noise power admitted by a
receiver with passband :math:`[f_1, f_2]` is therefore the spectral integral

.. math::

   N = \int_{f_1}^{f_2} S_N(f)\,df.

For a flat (white) spectrum, doubling the passband width simply doubles
:math:`N`, which costs roughly 3 dB of SNIR if the signal already fits inside
the narrower band. Under a realistic, frequency-sloping Wenz ambient noise
spectrum—shaped by surface wind and shipping activity—each narrow frequency
strip contributes differently according to its local spectral density. A single
noise value quoted at one frequency therefore cannot describe every receiver.

The signal power undergoes an analogous spectral weighting. As sound propagates
over distance :math:`d`, geometric spreading distributes energy over an
expanding wavefront while frequency-dependent Thorp absorption :math:`\alpha(f)`
(in dB/km) removes energy exponentially with range. The resulting transmission
loss at frequency :math:`f` is

.. math::

   \mathrm{TL}(d, f) = 10k \log_{10}(d/d_0) + \alpha(f)(d-d_0)/1000.

Here both distances are in metres, the reference distance :math:`d_0`
is 1 m, and :math:`k` is the spreading exponent. The factor of 1,000
converts the absorbing path to kilometres. See the
:doc:`acoustic chapter </doc/src/users-guide/ch-acoustic>` for the
frequency dependence of :math:`\alpha`. Over a 10 km path, even a modest
difference in :math:`\alpha(f)` across the passband compounds into a substantial
gap in linear power. Integrating the attenuated signal power across frequency
sub-bands,

.. math::

   S = \int_{f_1}^{f_2} S_{\mathrm{tx}}(f)\,10^{-\mathrm{TL}(d, f)/10}\,df,

preserves the stronger contribution from the lower-frequency edge of the band,
whereas collapsing the entire passband onto the center-frequency loss hides it.

**Before running**, predict which measurement will expose this difference if
both packets still clear the decoding threshold. In the attenuation pair below,
the two means differ by 3.14 dB—a factor of about 2.06 in linear SNIR—yet a
packet-success counter would report the exact same result in both runs.

Configuring the hydrophone and channel in ARDORA
------------------------------------------------

Imagine selecting a hydrophone for a seabed instrument: one datasheet specifies
its operating passband, while a site survey characterizes the local ambient
noise spectrum. To determine whether telemetry reports will be decodable, we
need to know how much transmitted signal power survives inside *that same band*.
This showcase deliberately strips away channel access, retransmissions, and
queueing so that the physical-layer link budget stands alone.

Open ``AcousticComparison.ned`` to inspect the topology. An active packet source
feeds a transmitting `GenericRadio <https://inet.omnetpp.org/docs/4.8/api/types/inet.physicallayer.wireless.generic.GenericRadio.html>`__, while a second radio feeds a passive
sink. Two stationary mobility modules fix the antenna positions, and
:ned:`AcousticRadioMedium` models the intervening water. The source emits a single
14-bit abstract packet—small enough to keep attention squarely on signal physics
rather than protocol framing.

Because INET's dimensional signal representation models power as a function of
both time and frequency, the receiver admits only the energy falling within its
listening band. To ensure a fair comparison, both radios share the same center
frequency and bandwidth. In the first pair of runs, the link operates at 12 kHz
with a 1 kHz bandwidth over a 1 km path, and only the background noise model
changes:

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-37

The fixed reference has the same density at every frequency. In
``AmbientNoise``, wind speed and shipping activity shape the spectrum.
Which is louder? Here the ambient model gives about 19 pW integrated
over the band, against 65 pW for the fixed reference. Another choice
of wind, passband or reference could reverse that comparison.

Checking path loss without a receiver
-------------------------------------

The second pair of configurations moves the receiver to 10 km and drives a 1 W
source across a 4.16 kHz band centered at 45 kHz (spanning 42.92 to 47.08 kHz).
Because absorption increases steeply with frequency in this range, the lower
edge of the passband experiences noticeably less attenuation than the upper edge
and therefore contributes disproportionately to the total received power.
Averaging the decibel losses first before converting to linear power would
underestimate that contribution.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 49-52

Enabling frequency-resolved attenuation instructs the medium to evaluate
transmission loss across ten frequency intervals rather than only at the center
frequency. When interpreting the results, compare mean SNIR *within* each pair:
comparing the first and last bars directly would conflate simultaneous changes
in range, transmit power, center frequency, bandwidth, and background noise.

If you open the simulation in Qtenv, expand both radios and trace the first
transmission. At the configured sound speed, the leading edges of transmission
and reception should be separated by about 0.67 s at 1 km and 6.67 s at 10 km.
Check the reception duration separately: increasing the propagation distance
shifts the packet in time without altering its on-air duration for a given
bitrate.

Running the showcase
--------------------

Run the four configurations from
``showcases/acoustic``:

.. code-block:: sh

   for config in FixedNoise AmbientNoise CenterFrequency FrequencyResolved; do
       ardora -u Cmdenv -c "$config" -r 0 || exit 1
   done

Results
-------

.. figure:: figures/mean-snir.svg
   :width: 100%
   :alt: At 45 kHz, resolving the band raises the mean from −8.34 to −5.20 dB but lowers the minimum from −8.34 to −16.76 dB.

   Each row represents one received packet. A vertical tick through
   the dot means the minimum and mean coincide. Compare rows within
   each pair. The two pairs use different ranges, powers and bands.

In the 45 kHz experiment, applying one loss to every frequency makes
the whole band look alike. Once we resolve the spectrum, the low
frequencies contribute enough to raise the mean by 3.14 dB. The
high frequencies pull the minimum down by 8.42 dB. Imagine requiring
−10 dB. A test of the mean would pass both packets. A test of the
minimum would reject the second. The actual receiver uses a deliberately
low −100 dB threshold, so all four packets pass. These synthetic powers
help compare calculations. They cannot establish a modem's range.

Which average did you measure?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Take two equal slices of spectrum. In arbitrary linear units let
the signal powers be 4 and 4 and the noise powers 1 and 4. The
ratio of total powers is 8/5 = 1.6. The mean of the two ratios is
(4/1 + 4/4)/2 = 2.5. The ratio of totals gives more weight to
the noisier slice. Both calculations agree when the noise density
is flat across the band.

INET's dimensional receiver averages the **linear ratios** over
time and frequency for its mean test. Convert the result to decibels
after averaging. The scalar file also contains a histogram called
``minSnir``. Its ``mean`` field averages **packet minima** over
received packets. Here there is only one packet, so that field gives
the vertical tick in the plot.

With debug libraries installed, compare both readings directly from
``showcases/acoustic``.

.. code-block:: sh

   run=$(mktemp -d)
   ardora --debug -u Cmdenv -c FrequencyResolved -r 0 --result-dir="$run" \
       --cmdenv-express-mode=false --cmdenv-log-level=debug >"$run/log" 2>&1
   grep 'Computing mean SNIR' "$run/log"
   grep -A2 '^statistic AcousticComparison.receiver minSnir:' "$run"/*.sca

Look for ``meanSNIR = 0.301694`` in the log and approximately
``0.021096`` in the histogram. Apply :math:`10\log_{10}(x)` to each
and check the bottom row. Now try ``CenterFrequency``. Why do the
two values coincide there?

The :download:`README <../README.md>` documents the source powers and reference
units.
