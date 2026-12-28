Choosing an underwater physical link
====================================

A sensor sends straight up to a buoy. A vehicle at the buoy’s depth listens
too. On a depth gauge the two receivers look equally far from the sensor.
On a chart one of them is well off to the side. Which instrument would you
use to predict when the vehicle hears the packet?

Draw the horizontal and vertical separations first. Their
hypotenuse gives the straight path through the water. Use that
path to calculate flight time, then check absorption and noise
before deciding which receiver can decode the packet.

Try the same route with a narrow optical beam. Even at close range,
the result now depends on which way the vehicle is facing.

For sound, start with :ned:`AcousticRadioMedium` and ask how long a pulse
takes to travel the straight-line distance. For light, start with
:ned:`OpticalInterface` and ask whether the receiver lies inside the beam and
faces the source. When comparing the two, count useful bytes at the
destination over the **entire route**. A fast link available for only one
sample can carry less data than a slow link available throughout.

.. figure:: figures/coastal-observatory.svg
   :align: center
   :width: 100%
   :alt: A survey vehicle, underwater sensors, a buoy and a coastal station.

   Overview of the coastal observatory domain explored across the underwater
   showcases. Follow an autonomous survey vehicle in 3D, compare physical
   acoustic and optical link budgets, or trace observations upward through a
   surface buoy to shore.

Motion and physical links
-------------------------

Start with :doc:`silentline/doc/index`. Send two packets across nine
listening stations. Can you move a collision 300 m east by changing
only one transmitter’s clock?

Follow a temperature reading from a submerged sensor to shore. In
:doc:`coruna/doc/index`, the closest reading takes the longest to arrive.
In :doc:`coruna/doc/collection`, two stations share a receiver. Compare
the arrival times of their bursts to see why delaying one station’s
transmissions doubles the number of readings delivered on this voyage.

The other showcases explore vehicle motion, propagation, imported
ray-tracing channels and optical links.

.. toctree::
   :maxdepth: 1

   silentline/doc/index
   ../underwatermobility/doc/index
   coruna/doc/index
   coruna/doc/collection
   ../acoustic/doc/index
   reception/doc/index
   ../acousticmodems/doc/index
   ../acousticenergy/doc/index
   ../acousticchannels/doc/index
   bellhop/doc/index
   ../acousticmobilereplay/doc/index
   ../underwateroptical/doc/index
   ../autonomousobservatory/doc/index
   ../observatoryfleet/doc/index
   ../observatoryiii/doc/index
   ../observatoryiv/doc/index
   ../observatoryv/doc/index
   ../observatoryvi/doc/index

Once a single link is well understood, add multiple contending transmitters and
multi-hop relays in :doc:`networking`.

Reproducing the plots
---------------------

Run ``python3 showcases/underwater/plot_results.py OUTPUT`` from the ARDORA
root with Python 3.10 or later. This reads the prepared tracks and published
results. Look under ``OUTPUT/showcases`` for the depth, mean SNIR, CSMA and
Slotted FAMA figures. The channel-snapshot and charted-gateway pages provide
their own commands for plotting fresh simulation outputs.

To regenerate the cross-showcase lesson figures, point the environment
variables below at the result directories produced by the corresponding pages
(each input argument is optional; use run 0 after verifying captures with each
showcase's analyzer). The four timing schematics and the harbor track map rely
only on published timings and the bundled vessel track, requiring no extra
result files:

.. code-block:: sh

   python3 showcases/underwater/plot_lessons.py OUTPUT \
       --ranging "$ranging/DbrLive-#0.csv" \
       --delivery "$scheduled/DbrLive-#0.csv" \
       --bearers "$adaptive/WeightedEnergy.csv" \
       --channels "$replay/plots/comparison.csv" \
       --tracking "$ais/TrackingOutage-0.csv"

The script writes its figures beneath ``OUTPUT/<showcase>/doc/figures``. Each
plot illustrates a single simulation run; packets and tracker samples drawn
from one run are correlated and do not represent independent seed repetitions.
