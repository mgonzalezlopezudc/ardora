How gateways carry a reading to shore
=====================================

The buoy has decoded a message. Does the age of the observation
start at the seabed or here at the surface? Follow the first
timestamp assigned to the record.

An acoustic UDP packet can already contain an observation. In the
JANUS example a validated message causes the buoy to create one.
Once the observation exists, track ``(sourceId, sequence)`` and the
original creation time :math:`t_{\text{gen}}` as it travels over
Ethernet, terrestrial or satellite VDE, or waits in a bundle for
a later contact.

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
contact windows are known in advance and storage bridges the gaps between them.
Use the **adaptive multi-bearer gateway**
(:doc:`../maritimegatewayvde/adaptive/doc/index`) when UDP, VDE-TER, and
VDE-SAT compete for the same queued observations—and see how out-of-order
deliveries emerge when configured delay estimates diverge from live service
latencies.
