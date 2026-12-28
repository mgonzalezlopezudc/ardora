23. Reservation protocols and scheduled access
==============================================

.. image:: ../chapter-art/users-guide/scheduled-access.webp
   :class: chapter-art
   :width: 100%
   :alt: Three seabed stations share a receiver beneath a surface buoy, with only one transmitting.

A clock and a reservation solve different problems. A common clock tells
stations where boundaries lie. An assignment tells one station that a
particular opportunity belongs to it. Neither guarantees reception if
the guard is too short or the receiver hears another interferer.

How much silence should a schedule leave?
------------------------------------------

Call the travel times to the buoy :math:`\tau_A` and :math:`\tau_B`.
After A stops transmitting, B leaves a silent interval :math:`g`
called a **guard time**. Start the clock at the end of A's transmission.
The last bit of A reaches the buoy at :math:`\tau_A`. The first bit
of B arrives at :math:`g+\tau_B`. To keep them in order without
overlap, choose

.. math::

   g \ge \max(0,\tau_A-\tau_B).

The guard depends on the **difference** in travel times, not simply on
the distance between transmitters. Order matters too. If the more distant
sensor transmits first, its signal spends longer in transit and the
nearer sensor's burst can catch up with it.

Return to the :doc:`300 m line <sharing>`. Place the buoy 240 m from
A and 60 m from B. Sound takes 160 ms from A and 40 ms from B.
If A sends first, B must leave a 120 ms guard.
**Reverse the order.** A can follow B immediately because A's
signal has farther to travel. If one schedule must work in both
directions, use the larger guard. With several receivers, check
the worst difference across all of them. Allow extra time for
clock error, movement and late echoes. A full maximum flight time
is a conservative allowance for propagation alone.

A schedule divides time into slots, intervals in which frames may start.
A clock tells a sender when a slot begins. **Slotted ALOHA** lets
several senders try that slot. **Time division multiple access**
(TDMA) can give it to a particular sender. A guard helps with
neighbouring slots. It cannot separate two packets sent in the
same slot at the same range.

When does a reservation help?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose A and B can both reach a buoy but cannot hear one another.
Each is a **hidden terminal** from the other's point of view. If A
asks for permission and the buoy answers, B may hear the answer even
though it missed the request. That answer lets B defer. Both requests
can still collide, but losing a short request costs less airtime than
losing a long measurement.

This is the idea behind Slotted Floor Acquisition Multiple Access
(FAMA). The **floor** is permission to use the channel. The request to
send (RTS) and clear to send (CTS) cost time even when nobody else
is waiting. Compare delay as well as delivery in the
:doc:`reservation experiment </showcases/acousticfama/doc/index>`.
A broadcast has no single receiver to grant permission. With
``allowBroadcast`` enabled, ARDORA can send broadcast data directly
in a contention slot. Two synchronized senders can still collide.

.. _ug:tone-round:

What can a short tone tell you?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If three instruments all try to send a large observation, let them
announce their intentions first. In ARDORA's pilot-based variant
of T-Lohi, a **pilot** is a short signal in a frequency band assigned
to one station. Hearing energy in two other bands tells a sender
that it has company. The tones carry no measurement data.

.. figure:: pilots.svg
   :width: 100%
   :alt: Three sources use pilots at 10, 10.4 and 10.8 kHz. The relay and buoy have assigned but idle bands at 11.2 and 11.6 kHz.

   Count gaps as well as bands. Five bands of 200 Hz occupy 1 kHz
   in total. With four 200 Hz gaps the outer edges span 1.8 kHz.
   This assignment belongs to the capstone experiment.

In the :doc:`capstone </showcases/maritimecapstone/doc/index>`,
the three sources contend at 1 s. Each detects two other pilots by
1.105 s. Each then draws a number of slots to skip. The random
choice breaks the symmetry that kept them transmitting together.
Two stations can draw the same number, so they check again before
sending. A quiet result is local evidence. A distant or weak tone
can escape detection.

Try the :ref:`access calculator <maritime-explorer-mac>`. The
contention phase ends after 105 ms even if you increase the guard.
At 300 m a pilot takes 200 ms to reach a peer. The peer therefore
finishes deciding **95 ms before** the first energy can reach it.
Extending the guard leaves more time between bursts, but the peer
still makes its decision too soon.

Choose an underwater access method
----------------------------------

Start by asking what each sensor knows. Does it have a synchronized
clock? Does it know which slot belongs to it? Can it hear a neighbour
in time to defer? Each row below uses a different answer.

.. list-table::
   :header-rows: 1
   :widths: 30 32 38

   * - Interface
     - Channel-access decision
     - Key parameters & pitfalls to check
   * - :ned:`AcousticInterface`
     - Transmit immediately when ready (ALOHA)
     - Frame overlap at the receiver
   * - :ned:`AcousticCsmaInterface`
     - Sense local carrier before transmitting
     - Peer-to-peer propagation blind window
   * - :ned:`AcousticSlottedAlohaInterface`
     - Contend only at common slot boundaries
     - ``epoch``, ``slotDuration``, ``probability``
   * - :ned:`AcousticTdmaInterface`
     - Transmit in an assigned slot each frame
     - ``slotCount``, ``assignedSlot``, and guard time
   * - :ned:`AcousticFamaInterface`
     - Reserve floor via slotted RTS / CTS handshake
     - Round-trip delay, control airtime, listening energy
   * - :ned:`AcousticToneAccessInterface`
     - Contend on a separate narrowband tone channel
     - Tone range, synchronization, and dual-radio power

In the :doc:`scheduling experiment </showcases/underwater/scheduling/doc/index>`
two synchronized nodes can choose the same slot. A static assignment
keeps them apart. You still need to check the largest frame.

.. math::

   T_{\text{tx}} \le T_{\text{slot}} - T_{\text{guard}}.

A 2 s slot with a 0.5 s guard allows **1.5 s** of airtime.
The 49-byte report occupies 0.996 s, leaving another 0.504 s
unused before the guard begins. The guard is a minimum allowance.
The actual silence between transmissions also depends on the
frame length. The slotted interfaces check the configured maximum
packet size when they start.

.. figure:: maritime/qtenv-acousticnetwork.png
   :width: 72%
   :alt: Qtenv canvas of the acousticnetwork showcase showing two sensors, a surface buoy sink, and the acoustic radio medium.

   ``Csma`` in ``showcases/acousticnetwork`` opened in Qtenv. The two sensors
   contend for the same buoy over the shared :ned:`AcousticRadioMedium`.

A common clock does not assign a turn
-------------------------------------

In ``showcases/acousticnetwork/schedule.ini``, ``Slots`` lets either
sensor use a 2 s boundary. In run 0 both first reports start at 2 s and
overlap entirely at the midpoint buoy. ``Assigned`` gives A the 2 and
6 s slots and B the 4 and 8 s slots. All four reports arrive, though B
waits until its assigned turn. Each 2 s slot has a 0.5 s guard and admits
at most 1.5 s of transmission. The example's 0.996 s frame fits.

The :doc:`scheduling experiment </showcases/underwater/scheduling/doc/index>`
provides runnable commands and both reporting phases. In run 0 the counts
out of four are 0 for ``Immediate``, 4 for ``Sense``, 2 for ``Slots`` and
4 for ``Assigned``. In run 1 B's report becomes ready half a second later
and all four schemes deliver four. Compare both the count and delay of
received reports. A mean over survivors omits lost readings. ``Sense``
uses different framing overhead, so that comparison changes more than
just the access rule.

Compare access with forwarding
------------------------------

Before :doc:`Lab 2 </tutorials/maritime/doc/labs>`, draw three rows
for the three senders. At the same instant each wants to announce
its packet. What could break the tie? A request to send can itself
overlap a competing request. In the pilot scheme each receiver can
observe more than one occupied band before it chooses a backoff.

.. video:: /showcases/maritimecapstone/doc/mac-contention.mp4
   :width: 100%
   :playsinline:
   :alt: Simultaneous underwater sources compete for access under three different rules.

Pause before the first data burst that survives. In the
:doc:`contention comparison </showcases/maritimecapstone/doc/index>`
count observations at the buoy, then count attempts. Immediate access
and the reservation control each deliver zero of nine in this run.
The pilot scheme delivers nine. This experiment changes the access
rule on the same topology. A relay that suppresses a duplicate after
a successful reception makes a different decision. Keep this table
for :doc:`Chapter 26 <relay-timing>`.

Exercises and sources
---------------------

1. A is 240 m from the buoy and B 60 m away. At 1,500 m/s their
   travel times are 160 and 40 ms. If A sends first, B needs a 120 ms
   propagation guard after A finishes. Reverse the order and zero guard
   suffices for this one receiver in the ideal calculation.
2. Both sensors have their second reports ready five seconds after
   their first. Why do those reports survive in ``Slots``, run 0?
   A is ready exactly at 6 s and takes that slot. B is ready at
   6.6 s and waits until 8 s.
3. Run ``Slots`` and ``Assigned`` for both phases in the scheduling
   experiment. Confirm counts 2 and 4 for ``Slots``, and 4 and 4 for
   ``Assigned``. Inspect departures if they differ. The result is a
   two-node timing example, not a general capacity estimate.

For handshake and broadcast behavior see the :doc:`FAMA experiment
</showcases/acousticfama/doc/index>`. :doc:`Chapter 24 <ch-janus>`
introduces a common signalling format and its own announced intervals.
