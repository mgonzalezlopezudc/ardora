1. A network at sea
====================

.. image:: ../chapter-art/users-guide/network-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends sound to a buoy while a ferry crosses the bay towards a coastal laboratory.

A seabed instrument takes three temperature readings, but the coastal
laboratory receives only two. A colleague suggests increasing the power
of the underwater transmitter. How could you tell whether the reading
was lost underwater or somewhere farther along its journey?

Imagine finding a copy of that reading in a receiver at the surface.
You could now concentrate on what happened between that receiver and
the laboratory. This gives us a practical way to investigate a loss.
Trace the reading from station to station. **Which station last
recorded it?**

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
one interface and submits it for transmission through another. Between
those events the reading may spend time in a queue. A log at the buoy
can therefore answer two separate questions. Did the reading arrive
intact? If so, did it ever leave the queue for transmission?

What does each station know?
----------------------------

The laboratory sees only the end of the journey. Other stations in the
bay face a similar difficulty whenever they have to act on incomplete
information. Consider what each station can observe for itself, what it
must infer and how much can change while it waits for an update.

The ferry turns
~~~~~~~~~~~~~~~

The ferry broadcasts its position and motion. The coast station plots
each reported position on a **nautical chart**, a map used for navigation.
It can use the latest report to estimate where the ferry will be when
the next one is due.

Suppose the last report puts the ferry on a northward course at 5 m/s.
If it holds that course and speed for 30 s, it will travel 150 m north.
Now suppose it turns east immediately after sending the report. At the
same speed it will travel 150 m east instead. Draw both displacements
from the reported position. The prediction error is the distance between
their tips, :math:`\sqrt{150^2 + 150^2} \approx 212` m.

An instantaneous turn makes the geometry simple. The important feature
of the example is that the station receives exactly the same report
in both cases. Until it gets another observation, it has no way to
distinguish the two tracks.

The survey vehicle declares arrival
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

An **autonomous underwater vehicle** (AUV) can follow a survey route
without continuous instructions from a ship. Each target on the route
is a **waypoint**. Underwater, the vehicle can estimate its distance
from a beacon by timing a sound signal. It moves while waiting for a
reply. A range measured earlier may describe a position it has left.

Suppose the controller takes a sample as soon as it estimates that
the vehicle is within 1 m of the waypoint. At an estimated distance of
0.8 m it triggers the sampler. Was the sample taken inside the site?

In a simulation we can look up the vehicle's position at the instant
of sampling. If the true distance was 1.3 m, the controller applied
its rule correctly and still missed the site. We need the true position
to evaluate the rule. Feeding that position to the controller would
remove the very uncertainty we want to study.

The buoy waits
~~~~~~~~~~~~~~

Farther offshore, the coast station may be beyond radio range. Draw a
satellite above the buoy. A satellite in low Earth orbit moves across
the local sky. The interval during which it is visible to an observer
is a **pass**. The buoy might have to wait for the next pass and then
for permission to transmit.

Suppose the instrument samples at 1 s, the buoy receives the reading
at 1.2 s and the next transmission opportunity opens at 10 s. How long
has the reading been waiting at the buoy? How old is it?

The answers differ because the two clocks start at different events.
The buoy has waited 10 − 1.2 = 8.8 s since reception, while **9 s** have
elapsed since sampling. A faster underwater link would simply make
the reading wait longer at the buoy if it still had to use the same
pass. Sampling closer to the pass could give the laboratory a fresher
reading, provided the time of observation is flexible.

Read the logs from shore back to the seabed
-------------------------------------------

Return to the missing temperature reading. To isolate the effect of
waiting at the buoy, connect it to shore by cable. The buoy can now
reach shore at any time, but its application still limits how often
it submits a reading to the network.

In both runs of tutorial Step 2 below, the instrument samples at 1, 4
and 7 s. The buoy must leave at least 5 s between submissions. Only
the maximum age of a reading changes, from 20 s in the first run to
2 s in the second. Age is measured from the instant of sampling.

**Predict which reading will expire under the shorter limit.** The
first reading arrives and leaves just after 1 s. The second expires
at 6 s. When is the buoy first allowed to submit it? If it expires
in the queue, which submission determines when the third can leave?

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

Read up the last column from the laboratory. Its two distinct readings
match the buoy's two submissions. The next row accounts for the gap.
The buoy discarded one of the three readings it had already accepted.
Increasing transmitter power cannot rescue a reading that reached the
buoy intact and then expired in its queue.

The counters locate the loss. To identify the reading, we also need
the schedule. The first submission put the next opportunity just after
6 s, too late for the second reading. Discarding that reading did not
restart the five-second interval, so the third could leave as soon as
it arrived just after 7 s. With several instruments sharing the queue,
we could check the identity directly by tracing each reading's source
and sequence number.

The :doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>` gives
the commands for the two runs, called ``slow`` and ``queue``. In
:doc:`Chapter 4 <ch-maritime>` we will calculate the fraction of a second that
made the difference.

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

A ship that can hear the seabed
-------------------------------

In the A Coruña simulations, the passenger ship *Mar de Lúa* approaches
the Atlantic coast of Spain. With an acoustic receiver below the waterline
and a radio above it, the ship can take the buoy's place as gateway for
a temperature instrument at sampling site E4CO. The same radio also
carries the ship's request for a **berth**, a place to tie up.

Compare the two messages. The ship knows when it creates its own
request. How could it know when the instrument took the temperature
reading? The instrument must supply that information, for example by
including a timestamp that the ship can interpret.

As you follow the voyage, keep a row for each message in your notebook.
Record when it was created, when it could first be transmitted, when
the destination received it and when the sender learned of success.
Leave an entry blank if the station you are observing has no way to
know the time.

In the :doc:`harbour replays <../course>` the chart is geographical
and the exchanges are simulated. We will compare several runs on this
route. Keep a separate clock for each. A request in one run cannot
cause a queue to form in another.

Now return to the ferry. Its reported northward motion gave the coast
station a prediction, but did not tell it which way the bow (the front
of the ferry) pointed.
Draw a current flowing across its route. In :doc:`Chapter 2 <chart>` we will
work out what the coast station should plot even if every report arrives.
