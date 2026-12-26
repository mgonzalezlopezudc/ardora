How gateways carry a reading to shore
=====================================

Stop the replay when the buoy decodes the underwater message. In one
experiment the observation has already aged during the crossing. In another
its clock starts right here. Find the module that gave it a timestamp.

In the UDP example :ned:`MarineObservationSource` timestamps a measurement
underwater. In the JANUS example the underwater signal is an acoustic message.
:ned:`MarineJanusEventMapper` turns its reception into a new observation at
the buoy. The two clocks therefore start at different places.

Follow ``(sourceId, sequence)`` and the original creation time
:math:`t_{\text{gen}}`. A **bearer** is the service that carries the
observation on its next leg. It might be Ethernet or a terrestrial or
satellite VHF data exchange (VDE) link. The observation can also wait in a
bundle for a later opportunity.

.. figure:: ../scheduledobservation/doc/figures/route.svg
   :width: 100%
   :alt: Two acoustic hops feed a surface gateway and two scheduled links.

   End-to-end architecture of a multi-hop coastal observatory. At the
   underwater relay, ask whether the packet can advance upward; at the surface
   gateway, ask when and over which bearer to submit it; at shore, ask how old
   the displayed reading has become.

Start with a continuously connected buoy
----------------------------------------

Begin with five focused studies that keep the surface link available while
varying the underwater channel, gateway buffering, and surface bearer:

.. toctree::
   :maxdepth: 1

   ../maritimegateway/doc/index
   ../maritimegatewayimport/doc/index
   ../maritimegatewayjanus/doc/index
   ../maritimegatewayvde/doc/index
   ../maritimegateway/freshness/doc/index

Remove continuous connectivity and rank competing bearers
---------------------------------------------------------

Next, introduce intermittent contacts and competing multi-bearer links:

.. toctree::
   :maxdepth: 1

   ../scheduledobservation/doc/index
   ../maritimegatewayvde/adaptive/doc/index

These final two studies address complementary architectural questions. Use
**scheduled delivery** (:doc:`../scheduledobservation/doc/index`) when future
contact windows are known in advance and storage bridges the gaps between
them. In the :doc:`adaptive gateway experiment
<../maritimegatewayvde/adaptive/doc/index>`, UDP, VDE-TER and VDE-SAT compete
to carry the same readings. Compare the predicted delays with the actual
travel times to explain why a newer reading can overtake an older one.
