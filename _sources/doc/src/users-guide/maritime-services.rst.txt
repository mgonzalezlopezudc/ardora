When can the ship clear a warning?
===================================

A buoy drifts, the port warns approaching ships and a crew puts the buoy
back. At 385.662 s the ship receives the restored position. **Should the
warning disappear?** The port has yet to withdraw it. ARDORA keeps two
records aboard, one for the mark's position and one for the authority's
warning.

.. figure:: warning-times.svg
   :width: 100%
   :alt: Both ships learn of the warning 8.693 seconds late. One clears it at 407.413 seconds. The other still shows it at 480 seconds.

   In the :doc:`A Coruña exercise </showcases/vdes/coruna/doc/index>`,
   the broadcast about the buoy and the cancellation travel separately.
   The orange intervals measure how long each display lags the authority.

Reconstruct the display
-----------------------

From a release build, run the following in the project root.

.. code-block:: bash

   source ./setenv
   python3 tests/maritime/harbour_services.py --mode release

Open the printed results directory. Compare ``ConnectedPort`` with
``MissedCancellation``. Keep the ship's track and simulation clock fixed.

#. Read ``received.nmea`` for the Automatic Identification System (AIS)
   messages. Message 21 describes an aid to navigation. At 190 s the
   buoy reports a position alert with an unavailable timestamp. A later
   report supplies a usable second. The first alert alone leaves the
   position status unknown.
#. Look for ``FI31 received`` in ``run.log``. Function identifier 31
   selects the weather and water-level report inside AIS Message 8.
   The display goes from zero to unknown to −35 cm. A repeat of the
   first measurement must leave the display at −35 cm. In ``AgeBoundary``
   even the first report fails the 30 s age limit. It is already 30 s old
   when queued and older by the time the ship decodes it.
#. Read ``warningsActive`` in the ship's terrestrial VHF data exchange
   (VDE) application scalars. The S-124 dataset identifies the warning.
   A cancellation must refer to that warning. In the second run the
   port omits the transfer, so the ship still displays one warning
   at the 480 s checkpoint.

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
:doc:`ch-bundles`.

Recover across two stations
---------------------------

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

The ``Routes`` exercise asks whether the bridge opened a route upload.
Look at the route edition and the opening receipt separately. In
``NoReceipt`` the receiver installs edition 2 while the sender sees no
opening receipt. In ``Bridge``, two consoles receive the same 50 sentences
with a 500 ms difference in age. These are experimental application
profiles based on public examples. They cover selected data fields and
events. They cannot establish IEC interoperability.

Listen for the next broadcast
-----------------------------

From the project root run ``python3 showcases/maritimeradio/check.py``.
The second receiver enters coverage late. Its first complete NAVTEX
text arrives at 184.521 s. With the NAVDAT digital file it arrives at
121.801 s. Compare ``NavdatDrop`` to see what happens when the first
receiver also misses part of the file. The two receivers then finish
together. The difference depends on the chosen payload, schedule and
airtime assumptions.

For a two-way comparison open ``LostReply`` in the same directory.
Digital selective calling (DSC) lets one station call another. The
called station selects a working channel, yet the caller hears no
answer. In ``WrongAddress`` the intended recipient is someone else.
Read both station states before inferring why the caller waited.
These exercises model routine traffic on controlled links. They omit
distress procedures and radio acquisition.
