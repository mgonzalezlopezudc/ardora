1. A network at sea
====================

.. image:: ../chapter-art/users-guide/network-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends sound to a buoy while a ferry crosses the bay towards a coastal laboratory.

The laboratory has received two of the three temperature readings it
expected from an instrument on the seabed. A colleague suggests increasing
the power of the underwater transmitter. What would you want to see before
agreeing?

Start by drawing the path to the laboratory. We need a place to put each
piece of equipment and a way to tell how far each reading travelled. The
most useful question to ask first is **who last saw the missing reading?**

A sketch of the bay
-------------------

Draw a line across a sheet of paper for the sea surface. Put a laboratory
on the coast and a **coast station**, a radio installation serving vessels
at sea, next to it. A ferry crosses the bay. Below its route, a survey
vehicle visits a row of sampling sites. Put the temperature instrument on
the bottom, well away from the ferry's route.

A ship's radio can reach the coast station through air. Seawater rapidly
attenuates the radio waves used for that link. Put a **buoy**, a floating
platform, above the instrument. A line and anchor hold it near its assigned
position. This arrangement is called a **mooring**. Hang an underwater
microphone, or **hydrophone**, beneath the buoy and mount a radio antenna
above it. The instrument can now send sound to the buoy and the buoy can
send a radio message to shore.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports directly to shore. Below it a submerged instrument reaches a buoy through another underwater node. The buoy forwards the reading to shore.

   Trace each arrow with a finger. In the lower drawing a second
   underwater node relays the message. Cross out that node and connect
   the instrument directly to the buoy to recover our first sketch.

The buoy acts as a **gateway**. It receives a complete reading through
one interface and sends it through another. We can put a probe between
the two. If the buoy received the reading intact, the underwater link
did its job. Follow the reading through the buoy's queue and on to shore.

What does each station know?
----------------------------

The same sketch gives us three problems. For each one, draw a small box
around the equipment that makes the decision. Cover the rest of the
drawing. Which facts can still get into the box?

The ferry turns
~~~~~~~~~~~~~~~

The ferry broadcasts its position and motion. The coast station plots
each reported position on a **nautical chart**, a map used for navigation.
It can use the latest report to estimate where the ferry will be when
the next one is due.

Suppose the ferry reports that it is moving north at 5 m/s. Thirty
seconds later, the station projects it 150 m north. If the ferry turned
east immediately after reporting and maintained its speed, it is now
150 m east. The two positions are about 212 m apart. The example assumes
an instantaneous turn. The station needs a new observation to detect it.

The survey vehicle declares arrival
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

An **autonomous underwater vehicle** (AUV) can follow a survey route
without continuous instructions from a ship. Each target on the route
is a **waypoint**. Underwater, the vehicle can estimate its distance
from a beacon by timing a sound signal. It moves while waiting for a
reply. A range measured earlier may describe a position it has left.

Imagine a sampling site with a radius of 1 m. The controller estimates
that the vehicle is 0.8 m from the centre and takes a sample. An
independent measurement later places the vehicle 1.3 m away at that
instant. The controller followed its rule. The sample missed the site.
In a simulation we can compare both positions at the same time. Giving
the controller access to the simulator's true position would change
the experiment.

The buoy waits
~~~~~~~~~~~~~~

Farther offshore, the coast station may be beyond radio range. Draw a
satellite above the buoy. A satellite in low Earth orbit moves across
the local sky. The interval during which it is visible to an observer
is a **pass**. The buoy might have to wait for the next pass and then
for permission to transmit.

Suppose the instrument sampled at 1 s and the buoy received the reading
at 1.2 s. The next opportunity to transmit opens at 10 s. The buoy
waits 8.8 s, but the reading is already **9 s old**. Even instantaneous
underwater delivery would leave the reading nine seconds old at opening.
A better design might change when the instrument samples. That only
works if the laboratory can choose when to observe the water.

Read the logs from shore back to the seabed
-------------------------------------------

Return to the missing temperature reading. We can settle the question
about transmitter power using a short experiment with a cable from the
buoy to shore. The cable removes the need to wait for a satellite.
The buoy still limits how often it forwards readings.

The instrument samples at 1, 4 and 7 s. The buoy must leave at least
5 s between submissions. A reading expires 20 s after sampling in
the first run and 2 s after sampling in the second. In both runs the
first reading reaches the buoy just after 1 s and leaves immediately.

**Predict the fate of the second reading.** Its two seconds run out
at 6 s. Can it leave five seconds after the first? If the buoy discards
it without transmitting, when could the third reading leave?

.. list-table:: Application counters from the two runs of tutorial Step 2
   :header-rows: 1

   * - Observation point
     - Counter
     - 20 s limit
     - 2 s limit
   * - Instrument creates a reading
     - ``generated``
     - 3
     - 3
   * - Buoy admits it
     - ``accepted``
     - 3
     - 3
   * - Buoy discards it while waiting
     - ``expiredInQueue``
     - 0
     - 1
   * - Buoy passes it to the surface network
     - ``submitted``
     - 3
     - 2
   * - Laboratory receives a distinct reading
     - ``unique``
     - 3
     - 2

Read up from the bottom. The laboratory counted two readings and the
buoy submitted two. The buoy had accepted three. Its expiry counter
accounts for the difference. Since the first submission occurred just
after 1 s, the next opportunity came just after 6 s. The second sample
had expired. The third could go as soon as it arrived just after 7 s.

The counters tell us where one reading was lost. Here the schedule
tells us which one. To confirm its identity independently we would
need a trace of individual readings with source and sequence numbers.
The :doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>` gives
the commands for the two runs, called ``slow`` and ``queue``. In
:doc:`Chapter 4 <ch-maritime>` we will calculate the fraction of a second that
made the difference.

A ship that can hear the seabed
-------------------------------

Return to the bay with a real chart in mind. The passenger ship
*Mar de Lúa* is approaching A Coruña, on the Atlantic coast of Spain.
The ship has a radio above the waterline and an acoustic receiver
below it. A simulated instrument at sampling site E4CO measures water
temperature.
A laboratory on land wants to know the temperature at the instrument.

Start a second page in your notebook for this voyage. Write one row
for the ship's request for a berth, the place where it can tie up.
Write another for a temperature measurement. Both use the ship's radio.
Only one originates aboard the ship. For each row, leave space for
the time of creation, the first possible transmission, the first
receipt and the time the sender learns of success.

In the :doc:`harbour replays <../course>` the chart is geographical
and the exchanges are simulated. We will compare several runs on this
route. Keep a separate clock for each. A request in one run cannot
cause a queue to form in another.

Try a different diagnosis
--------------------------

Now replace the cable with a radio hop to a coast station and a wired
hop from there to the laboratory. Suppose the buoy submitted all three
readings and the laboratory counted only two. Would that prove a radio
failure?

The last confirmed event would be a submission. Check reception at the
coast station and then delivery to the laboratory application. Even a
perfectly decoded packet can go to the wrong application port. The
:doc:`gateway experiment </showcases/maritimegateway/freshness/doc/index>`
lets you test that explanation.

Now return to the ferry. Its reported northward motion gave the coast
station a prediction, but did not tell it which way the bow (the front
of the ferry) pointed.
Draw a current flowing across its route. In :doc:`Chapter 2 <chart>` we will
work out what the coast station should plot even if every report arrives.
