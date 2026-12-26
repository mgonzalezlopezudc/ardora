Choosing a gateway after depth-based forwarding
===============================================

.. image:: ../../chapter-art/photorealistic/now-or-next-contact.svg
   :alt: A reading from a relay reaches the buoy. Send a datagram now or store the reading until a contact opens.

A depth-based routing (DBR) relay passes a reading to a shallower neighbour
until it reaches the buoy. The shore link may still be closed. Should the buoy
send a datagram immediately or store a bundle for the next chance to send?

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
