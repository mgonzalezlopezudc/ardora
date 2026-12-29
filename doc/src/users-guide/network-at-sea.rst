1. A network at sea
====================

.. image:: ../chapter-art/users-guide/network-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends sound to a buoy while a ferry crosses the bay towards a coastal laboratory.

A seabed instrument takes three temperature readings. Only two
reach the coastal laboratory. A colleague suggests increasing the
power of the underwater transmitter. What evidence would persuade
you to try it?

The answer depends on how far the missing reading travelled. If it
reached the surface intact, a stronger underwater signal would have
made no difference. To find out where the journey ended, we need to
know which stations handled the reading and what each one recorded.

A sketch of the bay
-------------------

Imagine a cross-section of a bay. On the coast, beside the laboratory,
stands a **coast station**, a radio installation that communicates with
vessels at sea. A ferry crosses the bay, broadcasting its position as
it goes. Below the ferry, a survey vehicle visits a series of sampling
sites. Farther offshore, our temperature instrument rests on the seabed.

The ferry can send its reports directly to the coast station. Why
can't the instrument use the same radio? Seawater rapidly weakens the
radio waves that carry the ferry's reports through the air. Sound,
however, can carry the readings through the water. We need a station
that can listen below the surface and transmit above it.

A **buoy** provides a floating platform for both tasks. A line and an
anchor form a **mooring** that holds the buoy near the instrument.
Beneath the buoy, an underwater microphone called a **hydrophone**
picks up the sound. Once the receiver has recovered the reading, the
buoy can send it to shore through a radio antenna above the water.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports directly to shore. Below it a submerged instrument reaches a buoy through another underwater node. The buoy forwards the reading to shore.

   The ferry reports directly to shore. The lower route includes an
   underwater relay that receives the reading and transmits it again.
   In our bay the instrument is close enough to reach the buoy directly.

The buoy serves as a **gateway** between the acoustic and radio links.
When it receives a reading, its application places the reading in a
queue. As soon as the forwarding rules allow, the application hands
the reading to the network for transmission to shore. We call this
handoff a **submission**.

Acceptance into the queue tells us that the reading crossed the water.
Submission tells us that the buoy tried to forward it. To establish
whether the laboratory received it, we need evidence from the other
end of the link.

Read the logs from shore back to the seabed
-------------------------------------------

To study what happens inside the buoy, begin with a simple experiment.
Keep the acoustic link from the instrument, but connect the buoy to the
laboratory by cable. The cable is always available. The buoy's
application, however, requires at least five seconds between successive
submissions. A reading that reaches its age limit while waiting in the
queue expires and the buoy discards it.

The instrument samples at 1, 4 and 7 s. In the first run the buoy
allows each reading to reach an age of 20 s. In the second it allows
only 2 s. In both runs, age starts at sampling, so the time spent
crossing the water counts against the limit.

**Predict the outcome of the second run.** Mark the three sampling
times on a line and place a deadline two seconds after each one.
Each reading takes just under 0.2 s to reach the buoy. The first
leaves immediately on arrival. Mark the next permitted submission
five seconds later. Which reading, if any, will have expired by then?
Only a submission starts a new five-second interval.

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

Read the last column upward, starting at the laboratory. Its two
distinct readings account for both submissions. At the buoy, however,
three readings entered the queue and only two left for shore. The
expiry counter accounts for the difference. We can now answer our
colleague. All three readings crossed the water intact, so increasing
transmitter power would leave the queueing problem unresolved.

**Which reading expired?** The counters locate the loss, while the
timeline identifies the reading. The second sample expires at 6 s.
Since the first submission occurred just *after* 1 s, the next
opportunity comes just *after* 6 s. Discarding the second reading
leaves the buoy free to send the third as soon as it arrives, shortly
after 7 s.

This inference depends on knowing the schedule. With several instruments
sharing a buoy, we could follow each reading through the logs using
the instrument's identity and a sequence number. In
:doc:`Chapter 4 <ch-maritime>` we will see how a small change in timing
can leave every counter in the table unchanged while a different
reading goes missing. The :doc:`seabed-to-shore tutorial
</tutorials/maritime/doc/index>` gives the commands for the two runs,
``slow`` and ``queue``.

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

What does each station know?
----------------------------

In the cable experiment we could locate the loss because we had
records from all three stations. The laboratory alone could tell us
only that a reading was missing. This distinction matters whenever we use a
simulation to study a decision. We can inspect the whole network,
but a station must act on the observations available to it at the
time.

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

The instantaneous turn makes the calculation easy. A real ferry
would follow a curve, but the coast station would still have to
wait for a new observation to detect the turn.

The survey vehicle declares arrival
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

An **autonomous underwater vehicle** (AUV) follows a survey route
without continuous instructions from a ship. At each target position,
or **waypoint**, it must decide when it is close enough to take a
sample.

One way to estimate distance is to send a sound pulse to a beacon
at the waypoint and time the reply. The farther the pulse travels,
the longer the round trip takes. During that interval the vehicle
continues to move, so even an accurate measurement of the travel time
can leave some uncertainty about the vehicle's position when it acts.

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

Now move the buoy beyond the coast station's radio range and let it
forward readings through a satellite in low Earth orbit. As the
satellite crosses the sky, it remains visible from the buoy for a
limited interval called a **pass**. Even during a pass the buoy may
have to wait for permission to transmit.

Suppose the instrument samples at 1 s, the buoy receives the reading
at 1.2 s and the next transmission opportunity opens at 10 s. How long
has the reading been waiting at the buoy? How old is it?

At 10 s the buoy has held the reading for 10 − 1.2 = **8.8 s**, but
the reading is already 10 − 1 = **9 s old**. If the underwater link
were 0.1 s faster, the buoy would receive the reading at 1.1 s and
hold it for 8.9 s. Its age at transmission would still be 9 s.

For a fixed transmission opportunity, the instrument could provide a
fresher reading by sampling closer to the pass. Whether that helps the
laboratory depends on what it wants to measure. A sample taken at 9 s
cannot tell us the temperature at 1 s.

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

When you follow the :doc:`harbour replays <../course>`, keep a
separate timeline for each run. The simulations share the geography
of A Coruña, but events in one run cannot affect another. For each
message, mark when it was created, when it could first be sent and
when the destination received it.

Now consider the same timeline from the ship's point of view. If the
coast station receives the berth request but sends no reply, which
of those times can the ship record? A simulator can show us the
reception at shore even when the ship has no evidence of it.

The coast station faces a related problem when it interprets a report
from the ferry. We described the ferry as moving north. Does that
mean its **bow**, the front of the vessel, also points north? In
:doc:`Chapter 2 <chart>` a current across the bay gives us a way to
tell those two directions apart.
