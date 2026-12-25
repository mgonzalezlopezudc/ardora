From a BELLHOP ray trace to a packet arrival
============================================

An underwater microphone, or hydrophone, 150 m from a transmitter hears a direct signal
and a surface reflection. Which of the two arrivals should set
the packet delay? Which should contribute to received power?

Use the geometry from :doc:`/doc/src/users-guide/water-column`
to predict both arrivals. BELLHOP traces rays through an ocean
profile. ARDORA can replay the resulting channel data for many
packets. Compare that replay with the analytical path before
changing the profile or rerunning the solver.

BELLHOP runs before the simulation. Its output describes the paths sound can
take, including reflections. In the replay :ned:`ImportedAcousticRadioMedium`
reads the converted data for the transmitting and receiving pair. The first
path sets the arrival time. The effective gain accounts for energy from
multiple paths. Compare the receiver’s start time with the direct path, then
check received power separately. A later echo can affect the second comparison
without changing the first.

.. figure:: bellhop.svg
   :width: 100%
   :alt: Two endpoints 150 m apart at depth 10 m. The direct path is 150 m and the reflected path is about 151.33 m.

   The surface path has the same length as a straight path from a mirror
   source 10 m above the water. Depth is exaggerated for clarity.

.. video:: bellhop-packets.mp4
   :width: 100%
   :align: center

``GeneratedFixedReplay``, run 0. Each arrow follows a complete transmission
through the generated channel. The direct and reflected paths carry the
same frame.

Predicting the first two arrivals
---------------------------------

Start with the fixed-geometry request in ``examples/acousticchannels``. Both
radios hang 10 m below the surface. The local z axis points up, so each radio
has z = −10 m. Their horizontal separation is 150 m. The seabed is flat at a
depth of 1,000 m and sound speed is constant at 1,500 m/s.

.. literalinclude:: ../../../../examples/acousticchannels/data/bellhop/generated-fixed-request.json
   :language: text
   :lines: 9-18

An **eigenray** is a ray that connects this source to this receiver.
A ray leaving the source at another angle might miss the receiver
altogether. Here two arrivals matter.

The direct eigenray travels :math:`d_1 = 150\text{ m}` in
:math:`\tau_1 = 150 / 1{,}500 = 0.1\text{ s}`. By the method of images, the
surface-reflected eigenray has the same length as a straight line from a mirror
source 10 m above the water, giving a vertical separation of :math:`2|z| = 20` m.

.. math::

   d_2 = \sqrt{150^2 + 20^2} \approx 151.327\text{ m}, \qquad
   \tau_2 = \frac{d_2}{c} \approx 100.885\text{ ms}.

The two arrivals are therefore separated by
:math:`\Delta\tau = \tau_2 - \tau_1 \approx 885\,\mu\text{s}`.

ARDORA's replay format summarizes the multipath impulse response using three
quantities: effective power gain, first-arrival propagation delay, and root-mean-square
(RMS) delay spread,

.. math::

   \sigma_\tau = \sqrt{\frac{\sum_i P_i (\tau_i - \bar{\tau})^2}{\sum_i P_i}},

where :math:`\bar{\tau}` is the power-weighted mean arrival time. For two
equal-power arrivals separated by :math:`\Delta\tau`, each lies
:math:`\Delta\tau / 2` from the mean, so :math:`\sigma_\tau = \Delta\tau / 2`.
This gives a spread near 442 µs for the 885 µs gap. In the
:ref:`echo calculator <maritime-explorer-echo>` the echo starts
at half amplitude, hence one quarter of the direct power. Its
normalized weight is 1/5. The mean is then one fifth of the gap
after the first arrival and the RMS spread is two fifths of the
gap, about 354 µs. Equal delays can give different spreads when
the powers differ.

Running the experiment without the solver
-----------------------------------------

Because the repository ships with a precomputed dataset, you can compare the
analytical link against its BELLHOP-generated counterpart immediately without
installing the external solver. From ``showcases/acousticmobilereplay``, run
both fixed configurations, each of which sends three 16-byte application reports
at 1, 6, and 11 s:

.. code-block:: sh

   for c in AnalyticFixedReplay GeneratedFixedReplay; do
       ardora --release -u Cmdenv -f generated.ini -c "$c" -r 0 \
           --result-dir="results/$c"
   done

Inspect ``logger.app[0] packetReceived:count`` in the scalar files: the
generated case delivers all three reports, illustrating once again that a
packet delivery count alone cannot reveal which channel model supplied the
underlying propagation parameters.

Regenerating the data
---------------------

To regenerate the dataset from scratch, obtain the external BELLHOP executable
qualified in ``examples/acousticchannels/README.md`` and point ``solver`` to its
absolute path. Working from ``examples/acousticchannels`` with a fresh output
directory (note that the input-preparation script itself runs without the
solver):

.. code-block:: sh

   out=$(mktemp -d)
   request=data/bellhop/generated-fixed-request.json
   python3 scripts/generate-bellhop-inputs.py "$request" "$out/inputs"
   python3 scripts/generate-bellhop-dataset.py "$request" "$out/fixed" --solver "$solver"
   python3 scripts/validate_channel_dataset.py "$out/fixed/playback"
   head -4 "$out/fixed/playback/links.csv"
   cd ../../showcases/acousticmobilereplay
   ardora --release -u Cmdenv -f generated.ini -c GeneratedFixedReplay -r 0 \
       "--*.radioMedium.datasetDirectory=\"$out/fixed/playback\"" --result-dir="$out/run"

Inspecting the link before trusting the packets
-----------------------------------------------

At 11,520 Hz, the generated table row from ``a`` to ``b`` reports a delay of
100.000001 ms, an effective power gain of 0.0000881125, and an RMS delay spread
of 0.442466 ms. Although the analytical model predicts virtually the same
first-arrival travel time, its power gain is roughly 0.000516526—nearly six
times larger. Close agreement on propagation delay says very little about
received signal power.

The generator saves the BELLHOP inputs and the arrival of each
ray. ARDORA reads one normalized row for the link. The receiver
therefore sees the combined effect of the paths. To follow the
same link as a platform moves, replace the fixed row with a sequence
of snapshots and continue with :doc:`../../../acousticmobilereplay/doc/index`.
