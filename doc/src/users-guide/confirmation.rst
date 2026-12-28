44. End-to-end reliability and delivery confirmation
====================================================

.. image:: ../chapter-art/users-guide/confirmation.webp
   :class: chapter-art
   :width: 100%
   :alt: A coastal laboratory operator checks a receiver as a survey ship transmits from outside the harbour.

The vessel reports two successful transmissions. The laboratory has
no file. Before changing the radios, write the event that caused each
success counter to advance. Which of those events required the
laboratory to have a complete, usable object?

Follow the evidence from one end to the other
----------------------------------------------

A transmitter can finish a burst without a receiver. A receiver can
decode all its bits and pass them to a bridge that forwards to the
wrong port. Even when all segments reach the right port, the final
one may arrive too late. Each additional observation narrows the
place to look for failure.

When two successful transfers deliver no object
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Open ``bulk-observatory.ini`` in ``showcases/maritimegatewayvde``.
:ned:`MarineBulkObservationSource` splits a 320-byte object across two
segments. :ned:`MarineBulkObservationSink` needs both segments and a
valid checksum before the deadline.

Use ``-f bulk-observatory.ini`` and run number 0 for each configuration.
The ship reports ``completedSuccess = 2`` in all three runs. Check the
shore application to see which run produced a complete object.

.. list-table:: Same sender count, three different shore outcomes (``bulk-observatory.ini``)
   :header-rows: 1
   :widths: 28 18 54

   * - Configuration
     - Ship ``completedSuccess``
     - Outcome at ``shore.app[0]``
   * - ``BulkTer``
     - 2
     - ``completedObjects = 1``, ``completedObjectBytes = 320`` (complete object)
   * - ``BulkTerShoreExpiry``
     - 2
     - ``expiredObjects = 1``, ``expiredSegments = 1`` (12 s age limit exceeded)
   * - ``BulkTerUnboundShorePort``
     - 2
     - Neither completion nor expiry (bridge sent to unbound UDP port 3001)

In the first case the laboratory can prove that it received the whole
object. In the other two cases it cannot. Now reverse the question.
If the sender sees no confirmation, can it conclude that the object
failed to arrive?

What can the sender prove?
--------------------------

Run ``Gap`` in ``showcases/maritimeltp``. The Licklider Transmission
Protocol (LTP) adapter sends a bundle at 2 s. The link closes at
2.05 s while the packet is in flight. The sink delivers the reading
at **2.100888 s**. The peer's reception report waits for the link
to reopen at 8 s and reaches the sender at **8.100464 s**.

Compare ``deliveredAtNs`` at the sink, in nanoseconds, with
``ltpConfirmedAt`` at the sender, in seconds. The report confirms
reception of the LTP block at the peer. To prove that the destination
application accepted the reading, we needed the sink's own record.

In ``UnannouncedGap`` the physical outage is identical. Without advance
notice the sender keeps its timer running. It submits two more copies
and never receives confirmation. The sink still delivers the reading
once. The wired test link isolates contact timing.

Which bytes does LTP repeat?
----------------------------

Compare ``Segmented`` with ``Repair``. The sender splits the 59-byte
bundle into four segments. The last asks the receiver to report which
bytes arrived. In ``Repair`` the link corrupts the second frame. The
receiver claims bytes 0–15 and 32–58. Only bytes 16–31 travel twice.
Check ``ltpDuplicateBlockBytes`` at the sender and ``ltpDelivered`` at
the receiver. The latter counts complete blocks handed to BPv7.

In ``ConcurrentRepair`` two bundles travel in separate sessions to the
same peer. One session finishes while the other repairs two gaps.
Run ``python3 showcases/maritimeltp/check.py`` from the ARDORA root
and inspect ``ConcurrentRepair/sensor.pcap`` under the printed directory.
Follow each session identifier separately. In this experimental
profile each session carries one complete, reliable bundle.

Close the two rows of the harbour log
--------------------------------------

In the :doc:`berth exchange <ch-vdes>`, the first confirmation proves
the request arrived, while the answer supplies the information the
crew wanted. In :doc:`the temperature exchange <ch-observations>`,
the ship receives five radio confirmations both with the correct port
and with an unbound port. Check ``Telemetry`` and ``UnboundPort``.
The laboratory records five and zero deliveries respectively.
A confirmation from the coast radio cannot certify an application
event beyond that radio. To confirm acceptance, the laboratory
application itself could return the source ID and sequence number
after it accepts each reading. Even then, a missing reply could
mean that the return path failed.

Part VI practical work — Account for every reading
--------------------------------------------------

Make a separate timeline for each of the following comparisons. Keep a
column for each source and record sequence. Include creation, admission,
submission, first receipt and the time a confirmation returns. Leave
unobserved cells blank. Three particularly useful controls are available.

* In :doc:`Step 2 </tutorials/maritime/doc/index>` keep the five-second
  spacing and reduce the record age limit. One record expires in the
  gateway. It never has a chance to fail on the channel.
* In Step 4 let all three enter storage. With an eight-second limit at
  the sink only two are usable. The oldest has already waited nine
  seconds by contact opening. Repeat the baseline in Step 5 with 3D
  support and compare the selected scalars before trusting the overlay.
* For the :doc:`surface observatory
  </showcases/maritimegateway/freshness/doc/index>` compare the bound and
  unbound shore ports. The same three radio successes correspond to
  three and zero distinct readings. Mean receipt age is undefined
  in the latter run.

For each failure propose one measurement that would disprove your
explanation. If a counter cannot change under the failure you suspect,
it cannot be your only test. In :doc:`Chapter 45 <fidelity>` we use that principle
to choose the simplest model capable of answering a question.
