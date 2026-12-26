Reporting which bundle blocks a provider protects
=================================================

.. image:: ../../chapter-art/photorealistic/check-both-blocks.svg
   :alt: Does protection cover just the payload, or also the primary block?

A bundle’s payload holds the reading. Its primary block identifies the bundle
and sets its lifetime. A provider can protect the reading without covering
that second block. Add ``bool protectsPrimary() const`` to implementations of
``IBundleSecurity`` so callers can tell which guarantee they have.

* For the existing payload-only integrity and confidentiality
  profiles, return ``false``. Keep each profile's existing
  ``encryptsPayload()`` result.
* For integrity over the primary block and payload, return ``true``
  from ``protectsPrimary()`` and ``false`` from ``encryptsPayload()``.

Compare the target blocks in the
:doc:`waypoint example </showcases/dtncollection/protection/doc/index>`
when checking your provider.
