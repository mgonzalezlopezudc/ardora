39. Intermittent connectivity and store-carry-forward communication
===================================================================

.. image:: ../chapter-art/users-guide/ch-bundles.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey ship has rounded a headland since leaving the mooring. It can now forward the stored reading to shore.

A buoy can collect a message from a submerged vehicle even when no
coast station can hear the buoy. A survey vessel passing the buoy could
take a copy and carry it into radio coverage. How would you draw a route
for that message?

Start with a reading taken at 1 s. Draw three horizontal lines, one
each for the buoy, the vessel and the coast station. Let time increase
to the right. At 5 s draw an arrow from the buoy to the vessel. At
25 s draw another from the vessel to shore. Trace the reading with a
finger. Every vertical move needs a link. Every horizontal move needs
somewhere to keep the data.

This drawing makes an assumption that matters at sea. We know the order
in which the vessel visits the two sites. A route based on a published
sailing schedule can use that knowledge. A buoy waiting for a chance
encounter may know only that a ship is within range now.

A route through time
--------------------

The vessel stores the reading and carries it to the next **contact**,
a time interval when it can send data to another node. The vessel waits
20 s, but the reading is already **24 s old** when that contact opens.
If the operator needs a reading less than 15 s old, the vessel is too
late before it sends a single bit.

Test your route with one change. Move the shore contact to 5 s and the
pickup to 25 s. Both links still work, but the vessel now needs another
visit to shore. Check whether the reading can survive until then.

A message held between visits is often carried in a **bundle**, a
unit of data with its own destination and lifetime. For the moment
treat the bundle as an envelope with a use-by time written on it.

.. figure:: maritime/contacts.svg
   :width: 100%
   :alt: A bundle created at 1 s crosses at 5 and 25 s. A 15 s lifetime ends before the second contact.

   Cover the link to shore and follow the first arrow. At 15 s,
   which node needs a copy for the onward transfer? Now uncover the
   second link at 25 s. A bundle created at 1 s with a 15 s lifetime
   has expired before that contact opens.

How often does the ship come by?
--------------------------------

Two ships each offer two brief pickups per hour. One visits at
00 and 30 minutes past every hour. The other visits at 00 and 10.
If the sensor samples at a random instant, which schedule gives
the shorter average wait?

For the evenly spaced visits, the wait ranges from zero to 30 minutes
and averages **15 minutes**. In the second schedule a sample is five
times as likely to fall in the 50-minute gap as in the 10-minute gap.
Within each gap it waits half the gap on average. Weight by the time
spent in each gap.

.. math::

   \frac{10}{60}\times 5 + \frac{50}{60}\times 25
   \approx 21.7\ \text{minutes}.

The longer gap hurts twice. More samples land in it, and each of
those samples tends to wait longer. The calculation assumes a uniform
sampling time, visits of negligible duration and room for every
waiting sample. A sensor scheduled to sample just before pickup
would see a different wait.

Can the vessel empty the queue?
-------------------------------

The waiting-time calculation quietly assumed an empty queue after
every visit. Test that assumption for a sensor producing 100 bytes
per minute. In the 50-minute gap it accumulates 5,000 bytes.

A five-second window at 8,000 bit/s carries at most 5,000 bytes
in that direction. One second spent establishing the link leaves
4,000 bytes before headers and retries, assuming the full rate is
available for the remaining four seconds. At least 1,000 bytes must
wait for the following visit. Over the whole hour the two visits
offer up to 8,000 bytes for 6,000 bytes of new data if both have the
same setup cost. Even this apparent surplus cannot prevent a backlog
immediately after the long gap, though the following visit may clear it.

These are illustrative
upper bounds. The contact schedule tells you when an agent may submit
data. To check how much got through, inspect transfers at the other end.

Test a route with no continuous path
-------------------------------------

Draw a window from 10 s to just
before 14 s. A sender can start one transfer per second and has five
records waiting. Count the starts at 10, 11, 12 and 13 s. The fifth
record needs another window. How much will it age if the next opening
is at 40 s? Even if it was created just as the first window opened,
it will already be 30 s old.

The shaded region is the open window. Each vertical mark is a
submission. Increase the window to 5 s, then double the spacing to 2 s.
The opportunities at 10, 12 and 14 s leave two records waiting. The
diagram counts starts only. It assumes the five records are already
queued and ignores transfer failures.

.. raw:: html
   :file: ../instruments/contact.html

In :doc:`tutorial Step 4 </tutorials/maritime/doc/index>` the buoy has
three records waiting and enough opportunities to send them. The
first was sampled at 1 s. The contact opens at 10 s. Before running,
decide whether any increase in bit rate can meet an eight-second age
limit for that first record. The wait alone has used nine seconds.

Move the contact opening to 8 s on your sketch. The same record now
has one second left for all remaining work. What could still prevent
delivery? Check setup time, records ahead of it and travel time. A
calendar of visits says when delivery becomes possible. The
:doc:`Bundle Protocol <ch-bundles>` gives each node a way to hold
and forward data during that journey.
