Reporting which bundle blocks a provider protects
=================================================

A caller that knows the payload has integrity protection still
needs to know whether that protection covers the primary block.
Add ``bool protectsPrimary() const`` to implementations of
``IBundleSecurity``.

* For the existing payload-only integrity and confidentiality
  profiles, return ``false``. Keep each profile's existing
  ``encryptsPayload()`` result.
* For integrity over the primary block and payload, return ``true``
  from ``protectsPrimary()`` and ``false`` from ``encryptsPayload()``.

Compare the target blocks in the
:doc:`waypoint example </showcases/dtncollection/protection/doc/index>`
when checking your provider.
