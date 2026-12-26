Reporting which bundle blocks a provider protects
=================================================

.. image:: ../../chapter-art/photorealistic/check-both-blocks.svg
   :alt: Does protection cover just the payload, or also the primary block?

A reading can pass its integrity check while the block that gives it a
lifetime sits outside the check. The bundle carries the reading in its
payload and the identity and lifetime in its primary block.

Make the coverage explicit. Add ``bool protectsPrimary() const`` to
implementations of ``IBundleSecurity`` so callers can tell which guarantee
they have.

* For the existing payload-only integrity and confidentiality
  profiles, return ``false``. Keep each profile's existing
  ``encryptsPayload()`` result.
* For integrity over the primary block and payload, return ``true``
  from ``protectsPrimary()`` and ``false`` from ``encryptsPayload()``.

Compare the target blocks in the
:doc:`waypoint example </showcases/dtncollection/protection/doc/index>`
when checking your provider.
