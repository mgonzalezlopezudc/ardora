Replaying an acoustic channel between moving vehicles
=====================================================

The surveyor has moved ten metres east since its first observation. Its
third observation takes exactly as long to reach the logger as the first.

Check the logger’s track. It too has moved ten metres east. The two
vehicles are still 150 m apart. That explains the delay. Does it also
explain the power at the receiver?

Follow three UDP observations along the recorded tracks. For each
departure ARDORA can calculate the direct path from the motion or
look up delay and gain in an imported channel. Match the endpoint
identities and departure time before comparing the two predictions.

.. figure:: figures/mobile-departures.svg
   :align: center
   :width: 100%
   :alt: Both endpoints move east at 1 m/s and remain 150 m apart.

   Each row shows both positions at departure. The dotted lines follow
   the moving endpoints. The arrows give the propagation delay in both runs.

In the analytical run, :ned:`MarineTraceMobility` supplies the positions and
:ned:`AcousticRadioMedium` calculates the path. In the replay,
:ned:`ImportedAcousticRadioMedium` reads the path from the same data set as
the motion. Compare **delay and received power separately**. Two paths can
take the same time and still deliver different amounts of energy.

.. video:: acousticmobilereplay-packets.mp4
   :width: 100%
   :align: center

``Imported``, run 0. Each of the three acoustic reports takes 100 ms to
reach the logger even as the surveyor moves.

Does motion always imply a changing delay?
------------------------------------------

Imagine riding aboard one of the moving platforms. If the partner vehicle holds
the exact same course and speed, its bearing and range never change. Expressed
in coordinates, the direct-path propagation delay depends only on the relative
position vector between the two nodes at departure time :math:`t`:

.. math::

   \mathbf{r}(t) = \mathbf{p}_b(t) - \mathbf{p}_a(t), \qquad
   \tau(t) = \frac{\|\mathbf{r}(t)\|}{c}.

Any translation shared by both platforms cancels out identically. At a constant
150 m separation and sound speed c = 1,500 m/s, the direct-path
delay stays fixed at 100 ms.

If the receiver moves away by 1 m each second, each extra metre adds about
0.667 ms of travel at 1,500 m/s. Over eight seconds the delay grows by
about 5.3 ms. That change is easy to miss when packets arrive seconds
apart. Plot **arrival time minus departure time** using the same edge of
each signal at both ends.

The replay uses the most recent channel snapshot until the next one
arrives (a *zero-order hold*). Even with smooth motion, delay or gain can
change in steps. Mark the snapshot times on your plot, then try shorter
intervals with the same tracks to see how much of each step comes from
sampling.

Keeping motion and channel data consistent
------------------------------------------

Check that the node trajectories :math:`\mathbf{p}(t)` match the tracks
used to generate the channel table. Otherwise a signal departing at time
:math:`t` can encounter the channel for a different position, even if the
run finishes successfully.

The :ned:`MobileChannelReplay` network pairs a surveyor and a logger, each equipped
with an acoustic interface. A UDP application sends a 16-byte observation at 1,
6, and 11 s. Both nodes operate 10 m below the water surface in a local frame
where east and south are positive horizontally and height increases upward.
Because both platforms translate east at 1 m/s, a changing absolute :math:`x`
coordinate alone never proves that the acoustic link geometry has changed.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :start-at: [Config Imported]
   :end-before: [Config Analytical]

In ``Imported``, the radio medium owns the channel dataset and maps endpoint
``a`` to the surveyor radio and endpoint ``b`` to the logger radio. Each
:ned:`MobileAcousticMobility` instance reads its own trajectory directly from that
same dataset. In the ``Analytical`` control, the mobility model extends
`BonnMotionMobility <https://inet.omnetpp.org/docs/4.8/api/types/inet.mobility.single.BonnMotionMobility.html>`__ to replay the same positions.
The medium calculates the direct path. Check the endpoint IDs before
interpreting the received power.

Reading one observation end to end
----------------------------------

The first packet starts leaving the surveyor at 1.000 s. Its leading edge
reaches the logger at 1.100 s. The frame takes 10 ms to send, so the
logger has the complete packet at 1.110 s. Use the first arrival for
propagation delay and the second for comparison with the application log.

The transmitter sends :math:`P_{\mathrm{tx}} = 1\,\mu\text{W}`. Multiply by
the imported power gain G = 0.000040 to obtain 40 pW at the receiver. With a
noise floor of 1 pW and no interference, the linear
signal-to-noise-and-interference ratio (SNIR) is

.. math::

   \mathrm{SNIR} = \frac{G\,P_{\mathrm{tx}}}{N}
   = \frac{0.000040 \times 1\,\mu\text{W}}{1\text{ pW}} = 40 \approx 16\text{ dB}.

Both models give the same 100 ms delay. The analytical model predicts
nearly thirteen times the power gain. Counting UDP deliveries alone would
miss that difference.

The second experiment below switches to a BELLHOP-generated dataset with two
multipath rays. Its effective channel uses the first arrival as the propagation
delay and sums the ray powers incoherently,
:math:`G_{\mathrm{eff}} = \sum_i |a_i|^2`, discarding relative carrier phase.
Contrast this with
:doc:`coherent reflection over the sea <../../wireless/maritimepropagation/doc/index>`,
where destructive phase interference from a second ray can actually reduce
received power.

Running the showcase
--------------------

Run from
``showcases/acousticmobilereplay``:

.. code-block:: sh

   ardora -u Cmdenv -c Imported -r 0
   ardora -u Cmdenv -c Analytical -r 0
   python3 check_replay.py results

Results
-------

Both configurations deliver all three observations with a propagation
delay of 100 ms. The imported gain of 0.00004 gives a linear SNIR of 40.
The analytical gain of about 0.000517 gives 517.

Inspecting replayed acoustic packets in Qtenv
---------------------------------------------

The default run ends at 12 s after three packets. To see the five packets
in the Qtenv capture, extend ``Analytical`` to ``25 s``.

.. figure:: media/qtenv-mobilereplay-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Analytical at 25 s showing survey-observation-0 through survey-observation-4 sent from surveyor (10.0.0.1:1025) to logger (10.0.0.2:5000) over UDP.

   Live Qtenv view of ``Analytical`` at ``25 s``. Events ``#29`` through
   ``#301`` log ``survey-observation-0`` through ``survey-observation-4``
   every 5 s from ``surveyor`` (``10.0.0.1:1025``) to ``logger``
   (``10.0.0.2:5000``) over UDP. Open the packets to compare the UDP/IPv4
   headers. The two vehicles stay the same distance apart.

What changes when the receiver moves away?
------------------------------------------

In the companion ``generated.ini`` study, the receiver moves from 150 m to
160 m away. Each packet departs at a snapshot time, so both models use the
same distance. The analytical model uses one direct path. The generated
dataset takes the first BELLHOP arrival for delay and sums the powers of
two eigenrays.

.. figure:: figures/gain.svg
   :width: 100%
   :alt: Delay increases from 100.667 to 106.190 ms. Analytical power gain falls from 5.11 to 4.70 and generated gain from 0.87 to 0.78, in units of ten to the minus four.

   Each pair represents one departure. Delay agrees to the nearest
   microsecond. The bars share a zero origin. At 1 s the analytical
   gain is about 5.9 times the generated gain.

Both moving runs deliver all three observations. To separate the effect of
motion from the choice of channel model, repeat the comparison with the
two fixed configurations.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in AnalyticFixedReplay GeneratedFixedReplay AnalyticMovingReplay GeneratedMovingReplay; do
       mkdir "$runs/$c"
       ardora --release -u Cmdenv -f generated.ini -c "$c" -r 0 --result-dir="$runs/$c" || exit 1
   done
   python3 ../acousticchannels/plot_comparison.py --generated "$runs" --output "$runs/plots"

The :download:`README <../README.md>` explains how to regenerate and validate
the dataset.
