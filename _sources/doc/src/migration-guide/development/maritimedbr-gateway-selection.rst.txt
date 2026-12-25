Choosing a gateway after depth-based forwarding
===============================================

A depth-based routing (DBR) relay can deliver a reading to the buoy
while shore is out of contact. Should the buoy send a datagram now
or put the reading into bundle storage?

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
