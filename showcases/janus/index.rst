Following a JANUS exchange
==========================

A buoy detects an acoustic alert. Can it act yet? In
:doc:`doc/propagation`, mark the departure, the first arrival and
the last arrival. The buoy spends 1.1 s receiving the frame before
it can check it for errors.

Use the same clock to study what changes as the transmitter moves,
when two vehicles listen at once and how long a decoder should
stay awake.

JANUS (NATO ANEP-87 Edition A, Version 2) lets underwater devices
exchange short messages in the 9.44–13.6 kHz band. In
:doc:`doc/scheduling`, use the same three events to interpret a
reservation for a repeat transmission 9 seconds later.

These showcases share the same :ned:`AcousticRadioMedium` and half-duplex
:ned:`JanusNode` stack operating on the original JANUS band with 64-bit
(8-byte) baseline packets. Run the configurations from ``showcases/janus`` with
the OMNeT++, INET and ARDORA environments loaded:

Follow one packet through the node. :ned:`JanusApplication` puts a message in
a queue. :ned:`JanusMac` listens for competing signals before
:ned:`JanusRadio` sends the frame. The receiving node has to decode it before
its application can count it. A delay before transmission calls for a look at
the sender’s measurements. A missing delivery after transmission calls for a
look at the receiver’s signal.

.. figure:: janus-frame-flow.svg
   :width: 100%
   :align: center
   :alt: The 64-bit header includes 34 application bits. Sensing, modulation, a scheduled repeat and forwarding ashore use different parts of the system.

   Start with the 34 application bits. In an announced repeat, eight
   of them tell the listener when to expect another frame. The four
   examples below the header illustrate different uses of the format.

.. toctree::
   :maxdepth: 1

   doc/propagation
   doc/contention
   doc/mobility
   doc/scheduling
   doc/wake

Reading the results and Qtenv captures
--------------------------------------

The propagation, contention, mobility and scheduling measurements use run 0,
seed set 0, over a 30 s simulation window. The wake experiment uses 12 s.
Qtenv projects the underwater scene onto the horizontal-distance and depth
plane. To reproduce the canvas views shown in these pages, use **Run Until**
with a stop time of ``2.31 s`` for ``PointToPoint`` or ``SimultaneousStart``,
or ``7.21 s`` for ``MobileNodes`` (the displayed clock shows the last processed
event). For uncluttered captures, disable next-event markers, message names,
and class names in Qtenv and pass
``'--*.visualizer.mediumVisualizer.displaySignals=false'`` so direct-send
arrows remain crisp without overlapping wave animations.

For exact microsecond timing, switch to ``Cmdenv`` with info-level logging and
query the generated scalar files with ``opp_scavetool``:

.. code-block:: sh

   ardora -u Cmdenv -c PointToPoint -r 0 --cmdenv-express-mode=false --cmdenv-log-level=info > PointToPoint.log
   rg 'Transmission started:|Reception started:|Reception ended:' PointToPoint.log
   opp_scavetool query -l -T s -f 'name =~ "baselineReceived:count"' results/PointToPoint-*.sca

Join each transmission's ``id`` to the listener's reception ``transmissionId``
and subtract ``startTime`` values to verify propagation delay; read
``baselineReceived:count`` to count valid packets delivered to the application.

Reproducing the plots
---------------------

From ``showcases/janus``, using an OMNeT++ Python environment with
``omnetpp.scave``, NumPy, and Matplotlib installed, run:

.. code-block:: sh

   data=$(mktemp -d)
   for config in PointToPoint LowerSoundSpeed Contention SimultaneousStart MobileNodes; do
       ardora -u Cmdenv -c "$config" -r 0 --result-dir="$data" \
           --cmdenv-express-mode=false --cmdenv-log-level=info > "$data/$config.log" || exit 1
   done
   python plot_results.py --results "$data"

The script writes three vector SVG charts into ``doc/figures``, correlating
departures and arrivals by transmission ID alongside MAC busy vectors and
listener delivery counts. Because each configuration plots a single seed-0 run,
the charts illustrate deterministic scenario mechanics rather than multi-seed
confidence intervals. Keep in mind that the straight-line acoustic medium and
abstract packet-level JANUS radio model timing and SNIR arbitration cleanly,
but require external acoustic calibration before making absolute field-range
predictions.
