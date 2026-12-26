Updating a gateway queue subclass
=================================

.. image:: ../../chapter-art/photorealistic/removing-a-record.svg
   :alt: Removing a record from a full queue releases one slot and the corresponding number of bytes.

Remove a reading from a full queue. Then offer another reading of exactly
the same size. If there’s a free slot and the second reading won’t fit,
check what happened to the byte count.

:ned:`MarineObservationGateway` now keeps both counts in a private queue.
Rebuild C++ subclasses and replace access to the former protected members.
Existing NED configurations can stay as they are.

* Read records through ``getQueuedRecords()`` and their combined serialized
  size through ``getQueuedBytes()``. The capacity parameters remain
  ``queueCapacity`` and ``queueByteCapacity``.
* Select a record by index and remove it with ``takeQueuedRecord(index)``.
  This updates the byte count. Save any needed header pointer before
  removal because references into the queue can become invalid.
* Prefer the normal UDP admission path. If a subclass inserts validated
  records itself, call ``tryEnqueueRecord({bytes, header, arrival, deadline})``.
  Supply the serialized ``BytesChunk`` and its matching ``MarineObservationHeader``.
  The method returns false if either capacity would be exceeded. The caller
  remains responsible for validation, expiry, event counters and scheduling.

Check the change with a record that exactly fills the byte budget.
Remove it, then offer a record of the same size. With one free slot
and no other arrivals the byte limit should allow the replacement.
