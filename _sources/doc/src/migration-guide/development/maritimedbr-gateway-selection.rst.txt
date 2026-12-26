Choosing a gateway after depth-based forwarding
===============================================

.. image:: ../../chapter-art/photorealistic/now-or-next-contact.svg
   :alt: A reading from a relay reaches the buoy. Send a datagram now or store the reading until a contact opens.

A reading climbs from one relay to the next by depth-based routing (DBR).
It reaches the buoy just as the shore link closes. The last relay did its
job. What should the buoy do until it can send again?

* For a UDP-only buoy use :ned:`MarineObservationGateway`.
* For a later contact follow ``DbrLive`` in
  ``showcases/scheduledobservation``. The adapter at ``sink.app[1]``
  passes the observation to :ned:`MarineDtnMultiBearerGateway` at
  ``sink.app[2]``. Check bundle admission and eventual shore delivery
  separately.

The former INET feature ``MaritimeDbrHandoff`` once selected
``MaritimeDtnGateway`` automatically. Later integrated builds required
both features for a bundle gateway. ARDORA builds both model groups
together. Select the gateway in the network configuration.
