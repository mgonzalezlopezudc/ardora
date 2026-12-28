.. _when-can-the-ship-clear-a-warning:

12. Maritime information services and navigational warnings
===========================================================

.. image:: ../chapter-art/users-guide/maritime-services.webp
   :class: chapter-art
   :width: 100%
   :alt: A buoy tender works alongside a red navigation buoy as seen from the bridge of an approaching vessel.

The :doc:`satellite chapter <satellite>` followed a transfer until a
message reached its destination. On the bridge of a ship, a more
difficult question remains. What should the crew believe now?

A buoy marks the edge of a channel into port. A mariner can use it
to judge where to steer. Such a marker is an **aid to navigation**.
If it drifts away from its assigned position, a ship following the
marker could stray outside the channel.

The port authority issues a navigational warning. A crew puts the buoy
back. At 385.662 s the ship receives the restored position. Should
the warning disappear from the display on the **bridge**, the part of
the ship from which the crew navigates?

Draw two rows in the ship's log. In the first, enter the last position
reported for the buoy over :doc:`AIS <ch-ais>`. In the second, enter
the last notice received from the authority over the :doc:`data service
<ch-vdes>`. The new position changes the first row. The second still
contains an active warning until the ship receives the corresponding
cancellation in this exercise.

Now imagine the ship misses that one message. Even if every later
position report arrives, the crew's display can disagree with the
authority's record. We can measure the duration of that disagreement.

.. figure:: warning-times.svg
   :width: 100%
   :alt: The same ship learns of the warning 8.693 seconds late in both runs. It clears the warning at 407.413 seconds in one run and still shows it at 480 seconds in the other.

   In the :doc:`A Coruña exercise </showcases/vdes/coruna/doc/index>`,
   the broadcast about the buoy and the cancellation travel separately.
   The gap at the left of each ship's bar measures the wait for the
   warning. Orange shows how long an obsolete warning stays on display.

Read a warning as a sequence of events
--------------------------------------

Think of a warning as a record with an issuing authority, an identifier
and a history. A later notice can cancel it. A position report describes
a physical object and follows a different history. In the example the
ship receives an S-124 dataset, a structured file for navigational
warnings. Keep the two histories side by side.

.. list-table:: Seconds from the start of the A Coruña exercise
   :header-rows: 1

   * - Time
     - Authority or mark
     - What the ship can infer
   * - 240
     - Authority issues a warning
     - Nothing until the file arrives
   * - 248.693
     - Warning still current
     - Ship accepts the warning
   * - 385.662
     - Position report submitted at 385 s
     - Ship receives the restored position. The warning remains active.
   * - 400
     - Authority withdraws notice
     - No change until cancellation arrives
   * - 407.413
     - Notice withdrawn
     - Only the ship receiving the cancellation clears it

Why does an 8.693 s delay appear on a short radio link? In
``showcases/vdes/coruna/harbour.ini``, the port application submits
the issue at 245 s and the cancellation at 405 s. Each file has
already waited 5 s before entering the transfer. From submission to
acceptance, the two delays are **3.693 s** and **2.413 s**. These
are separate runs from the berth enquiry in :doc:`Chapter 10 <ch-vdes>`, which
uses the same submission times.

Cover the last row. At 405 s, would a second position report help?
A new position can confirm where the buoy is. It carries no instruction
to remove a particular warning. To test that distinction, suppress the
transfer of the cancellation while keeping the position reports.

Reconstruct the display
-----------------------

From a release build, run the following in the project root.

.. code-block:: bash

   source ./setenv
   python3 tests/maritime/harbour_services.py --mode release

Open the printed results directory. Compare ``ConnectedPort`` with
``MissedCancellation``. Keep the ship's track and simulation clock fixed.

#. Open ``showcases/vdes/coruna/reports.xml`` for the submission
   times. At 190 s the shore station reports the buoy's alert bit
   with an unavailable UTC second. The ship displays unknown status.
   At 200 s the same bit with a valid second indicates displacement.
   The report submitted at 385 s clears the alert. Find
   ``Message 21 mmsi=992240011`` in ``run.log`` to see what the
   receiver decoded. The ship learns of the restoration at 385.662 s.
   The encoded sentences in ``received.nmea`` have no reception times.

#. Look for ``FI31 received`` in ``run.log``. Function identifier 31
   selects the weather and water-level report inside AIS Message 8.
   The display goes from zero to unknown to −35 cm. A repeat of the
   first measurement must leave the display at −35 cm. In ``AgeBoundary``
   even the first report fails the 30 s age limit. It is already 30 s old
   when queued and older by the time the ship decodes it.
#. Read the script's **480 s** checkpoint. It uses
   ``lastIssueSeconds`` and ``lastCancellationSeconds`` from the
   ship's terrestrial VHF data exchange application. The cancellation
   must identify the original S-124 warning. In ``MissedCancellation``
   the port omits that transfer. The ship still has one warning at
   the checkpoint. The scalar ``warningsActive`` describes the end
   of the run at 1,560 s.

**Why might a report appear to come from the future?** The timestamp
includes the day of the month, hour and minute, with no month field.
In ``PreviousFebruary`` the receiver is just past midnight on 1 March
2023. It reads day 1 at 01:00 UTC. That time is still ahead in March.
The matching time on 1 February lies just inside the exercise's window
of 28 days minus one second. The receiver accepts it. The usual 30-minute
limit would reject it. This test shifts the publisher's clock to inject
an old report without simulating a month of traffic.

The port issues the notice at 240 s and withdraws it at 400 s. Subtract
the issue time from the ship's acceptance time to get **8.693 s without
the warning**. Subtract the withdrawal time from the cancellation
acceptance time to get **7.413 s with an obsolete warning**. When no
cancellation arrives, report the elapsed time through the comparison
point. The final delay is still unknown.

Did the ship get the warning?
-----------------------------

A large warning may be divided into fragments for transmission. The
receiver must collect the required fragments before it can reconstruct
the whole file. A reply can identify missing fragments, or confirm that
the receiver obtained them. The reply itself must also traverse a link.

A timeout at the port leaves two possibilities. The ship may have
missed the warning, or the port may have missed the ship's reply.
To see the difference, follow the first western transmission in
``WarningPassage``. This exercise starts the transfer at 120 s and
stops before the ship changes stations.

.. code-block:: bash

   MODE=release tests/run-test tests/protocol/vdes/M20922VdeTerWarningSession.test

The test runs four cases. In the first, the ship receives ten fragments
and acknowledges the warning. In the second, the test discards the
tenth fragment between the receiving radio and the ship's link layer.
The ship identifies the missing fragment in its reply. The port sends
just that fragment again.

In the last two cases all ten fragments arrive on the first attempt.
When the first reply goes missing, the port repeats all ten. The ship
acknowledges them again and activates the warning only once. If that
second reply also goes missing, the port reports ``VDE_NO_ACK`` at
129.601 s. **The warning is already active aboard the ship.** The retry
schedule and timeout describe this ARDORA scenario. For a transfer
where the receiver can report several missing byte ranges, see
:doc:`Chapter 40 <ch-bundles>`.

Recover across two stations
---------------------------

As a ship moves along the coast, it may change which shore station
controls its VDE-TER service. A new station's radio coverage alone does
not update the ship's warning. The ship needs a current dataset from an
authority, and a cancellation must identify the notice it replaces.
Ordering and authority identity matter because an old issue or an
unrelated agency's notice can have the same number.

In ``showcases/maritimeservices``, run ``ardora --release -u Qtenv -c
Recovery -r 0``. This exercise uses a different clock. The port withdraws
the warning at 280 s. The vessel misses the western station's transfer
and asks the eastern station for an update at 470 s. The cancellation
arrives at 479.466 s. In ``Replay``, an old issue follows the cancellation.
Check that the old issue cannot reopen the warning. In ``TwoAgencies``,
a different authority's notice with the same number survives.

Ask when the controller changes
-------------------------------

Compare ``Recovery`` with ``AutoRecovery``. In the first exercise
the ship waits for a preset time. In the second it asks the new
station as soon as the terrestrial VDE controller changes and a warning
is still active. The same ship clears the warning **81.6 s earlier**
on this track.

.. figure:: warning-handover.svg
   :width: 100%
   :alt: The western grant becomes unusable at the change of station. East acknowledges the query at 395.546 s and delivers the cancellation at 397.866 s.

   The ship hears the western fragments after the change. The western
   grant belonged to the previous controller. East needs a fresh grant
   to send the cancellation.

From ``showcases/maritimeservices``, run
``ardora --release -u Qtenv -c AutoRecovery -r 0``. Watch the ship's
application while the two shore stations transmit. At 388.8 s the ship
queues the query. It first goes on air at 394.08 s. The reply at
395.546 s acknowledges the query. The ship clears the warning only
when it receives the matching cancellation at 397.866 s.

Try ``AutoNoFile`` next. East acknowledges the request but has no
dataset to return. The warning stays active at 720 s. In
``AutoEarlier``, west submits the cancellation one second earlier.
The ship clears it before changing station and sends no query.

Enable this application policy with
``*.ship.terApp.queryOnHandover = true``. It applies to a direct
change between controllers. Initial acquisition and reception after
a gap with no selected controller do not trigger it. The station
returns one configured file. A ship with several warnings cannot
assume that this file covers them all.

Which two transfers get through?
--------------------------------

In ``CongestedDeadline`` the eastern station has one data lane and
four requests for the same ship. The first three repeat the original
warning. The fourth answers the ship's query with the cancellation.
Each eastern request expires 13 seconds after submission.

Run ``PriorityDeadline`` on the same passage. The only change is
``*.shore[1].terApp.expediteReplies = true``. The station gives the
requested file the next available grant. Watch the ship's display
at 402.666 s, then compare the final station and ship counters.

.. list-table::
   :header-rows: 1
   :widths: 32 34 34

   * - Observation
     - ``CongestedDeadline``
     - ``PriorityDeadline``
   * - Eastern transfers confirmed
     - 2 of 4
     - 2 of 4
   * - Files delivered
     - Two repeats
     - One repeat and the cancellation
   * - Warning at 720 s
     - Active
     - Cleared

The same completion count can hide different information aboard.
With the usual 60-second lifetime, ``Congested`` and ``Priority``
both finish all four transfers. Priority advances cancellation by
19.2 seconds and delays two repeats. The policy is off by default.
It favours the configured reply file whatever its contents, so a
steady stream of queries could delay other traffic indefinitely.

Check what the bridge received
------------------------------

A route upload gives its equipment a planned path. A receipt that the
route was opened describes a later action by the recipient. Delivery,
installation and opening are distinct outcomes.

The ``Routes`` exercise asks whether the bridge opened a route upload.
Look at the route edition and the opening receipt separately. In
``NoReceipt`` the receiver installs edition 2 while the sender sees no
opening receipt. In ``Bridge``, two consoles receive the same 50 sentences
with a 500 ms difference in age. These are experimental application
profiles based on public examples. They cover selected data fields and
events. They cannot establish IEC interoperability.

Listen for the next broadcast
-----------------------------

Not every maritime service is a two-way data session. NAVTEX periodically
broadcasts maritime safety information as text. NAVDAT is a digital
broadcast service that can carry files. A receiver joining coverage partway
through a broadcast may have to wait for enough information to be sent
again. The following comparison uses the schedules and link assumptions
of these scenarios, rather than a universal latency for either service.

From the project root run ``python3 showcases/maritimeradio/check.py``.
The second receiver enters coverage late. Its first complete NAVTEX
text arrives at 184.521 s. With the NAVDAT digital file it arrives at
121.801 s. Compare ``NavdatDrop`` to see what happens when the first
receiver also misses part of the file. The two receivers then finish
together. The difference depends on the chosen payload, schedule and
airtime assumptions.

Part II practical work — Two gaps in a log
------------------------------------------

First return to the :doc:`vessel tracking experiment
</showcases/ais/vesseltracking/doc/index>`. In ``TrackingOutage`` the
ship stops transmitting at 150 s and restarts at 240 s. Use the same
linear reference track as ``ReliableTracking``. On a one-second grid,
mark the first missing prediction at 161 s and the first new one at
301 s. Why are 140 predictions missing after only 90 seconds of silence?

The last fix supports prediction for a while after shutdown. After
restart the transmitter still has to enter the channel and report.
The 300 samples include one common blank, so compare 299 available
predictions with 159. The mean errors of about 0.193 and 0.195 m
cover only the available predictions. Neither mean describes the
time for which the operator has no prediction.

Then put the ferry log aside. In the independent A Coruña runs,
calculate how long the authority and ship disagree between 240 and
480 s. Count both the late issue and the late withdrawal. You should
obtain 8.693 + 7.413 = **16.106 s** for ``ConnectedPort`` and
8.693 + 80 = **88.693 s** for ``MissedCancellation`` through the
checkpoint. We do not know the eventual clearance time in the second
case. The comparison measures stale information even when the receiver
continues to hear the buoy.

Write down one event that would restore each display. For the track,
look for a newly decoded usable fix. For the warning, identify the
matching cancellation. For the converse example, revisit the
:doc:`routine call <radio-services>` where a missing reply left the
caller uncertain even though the other ship acted.

So far we have used the buoy as a marker for ships. Now hang a
hydrophone beneath it. If two copies of a signal arrive less than a
millisecond apart, did the sender transmit twice? Start with the
:doc:`water column <water-column>` to see how sound bends, then use the surface
reflection in :doc:`Chapter 15 <multipath>` to account for a second arrival.
