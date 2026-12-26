Which resource does moving six bytes off AIS free?
==================================================

Twelve vessels each have six bytes of port information to broadcast. The
first request comes in at 132 s. Barely a quarter of a second later, all
twelve are in. Where would you put those messages if you also needed the
channel for position reports?

The VHF Data Exchange System (VDES, ITU-R M.2092) provides
dedicated channels for application-specific messages (ASM).
Offloading frees slots on the Automatic Identification System
(AIS) channels. The vessel still has to transmit the message.

In run 0 each vessel sends AIS Message 8 on a 25 kHz channel.
In run 1 it sends ASM Message 2 on a 16 kHz channel. Keep the
positions, reporting schedule, application submission times and
seed fixed. Compare the messages decoded by a single listener
at shore for each format.

.. figure:: exchange.svg
   :width: 100%
   :alt: Fleet of 12 to Shore, AIS Message 8. Fleet of 12 to Shore, ASM Message 2.

   Two alternative ways to send the same six bytes. The counts include each
   sender once at shore.

.. video:: asmoffloading-packets.mp4
   :width: 100%
   :align: center

``AsmOffloading``, run 1. Three of the twelve ships send the harbor message
on ASM. Each broadcast occupies one slot.

In one run :ned:`AisBinaryBroadcastApp` gives the six bytes to :ned:`AisMac`,
which also schedules the ship’s position reports. In the other
:ned:`AsmTrafficApp` gives them to :ned:`AsmMac` on a separate channel. Count
the slots freed on the Automatic Identification System (AIS) channels, then
check delivery at the coast. Moving a message still costs time on the ship’s
transmitter.

Which resource does offloading free?
------------------------------------

An application-specific message carries operational data beyond routine position
and navigation broadcasts. Transmitting those binary payloads through AIS
Message 8 forces application traffic and safety-critical position reports to
compete for the same pool of 25 kHz channel slots. Moving the application
traffic onto the dedicated 16 kHz ASM channels removes that source of air-interface
overlap from the AIS slot pool.

Two vessels can still choose overlapping slots and collide at shore. On
board each vessel, four services compete for one transmitter. The equipment
coordinator gives AIS first priority, followed by ASM, VDE-TER and VDE-SAT
in ITU-R M.2092 order. If a burst is missing at shore, check first whether
the coordinator let the ship send it.

Twelve vessels each offer six bytes, so shore can receive at most 12 × 6 =
72 useful bytes. A gain of 12 bytes means two more vessels got through. To
compare airtime efficiency, also measure how long each radio transmits. AIS
Message 8 and ASM Message 2 use different frames for those six bytes.

Putting the same request into two services
------------------------------------------

The experiment evaluates how many distinct vessels a single shore station can
decode during a short, synchronized burst of application demand. Open
``VdesCoastalShowcase.ned`` in ``showcases/vdes``, which inherits the harbor
network containing a vector of vessels and a coastal base station. Although the
two rows of ships on the canvas make vessel indices easy to read, the actual
radio geometry comes from the stationary mobility parameters, ensuring identical
positions and propagation paths across both runs.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 36-45

Each vessel runs both applications. The ``offload`` setting selects which
one submits the six ASCII bytes ``HARBOR`` and gives the other a negative
send time. The order stays the same in both runs. Submissions span 275 ms,
from the first at 132 s to the twelfth at 132 + 11 × 0.025 = 132.275 s.

Do the first and last vessels finish in that order?
---------------------------------------------------

A submission timestamp records only when the application hands a payload to
its service layer; the MAC must still locate an eligible transmission
opportunity. As a result, a vessel that submits later can be decoded first at
shore. Use the Maritime Mobile Service Identity (MMSI) to identify the first
sender. In run 0 the first decoded AIS Message 8 comes from 244001004 at about
132.2043 s. In run 1 station 244001006 sends the first decoded ASM Message 2,
which arrives at about 132.1858 s.

When reconstructing the cumulative delivery curve from the shore application
log, retain only the first receipt per Maritime Mobile Service Identity (MMSI)
matching the expected hexadecimal payload ``484152424f52``, and discard
receptions logged at other vessels. Because a broadcast can be decoded by
multiple listeners simultaneously, an unfiltered count of matching lines can
exceed twelve.

Start with MMSIs 244001005 and 244001006. Shore receives both messages in
the ASM run and neither in the AIS run. A missing entry in the application
log alone cannot tell you whether the ship deferred transmission or
interference prevented reception. This result comes from one seed. To
estimate an average gain across traffic patterns, repeat the comparison with
paired workloads.

Run the showcase
----------------

From ``showcases/vdes``, run both configurations with the ARDORA environment
loaded, or launch either run in Qtenv to inspect the harbor interactively:

.. code-block:: sh

   ardora --debug -u Cmdenv -c AsmOffloading -r 0
   ardora --debug -u Cmdenv -c AsmOffloading -r 1

.. figure:: qtenv.webp
   :alt: Qtenv shows the twelve coastal vessels and the shore receiver in the ASM run.

   The ``AsmOffloading`` run 1 setup in Qtenv.

Results
-------

All twelve vessels submit between 132.000 and 132.275 s. Count each sender
MMSI once in the shore application’s receive log over the full 190 s.

.. list-table::
   :header-rows: 1

   * - Service
     - Payloads received at shore
     - Application bytes received
   * - AIS Message 8
     - 10 of 12
     - 60
   * - ASM Message 2
     - 12 of 12
     - 72

These figures correspond to seed set 1. Even in the ASM run, each vessel's
shared equipment coordinator still verifies local AIS commitments before
admitting an ASM RF transmission. To separate a completed local send from actual
shore delivery, cross-check each vessel's request outcome against the shore's
``Received Message 8`` or ``Received ASM Message 2`` log entry for the same
MMSI.

.. figure:: delivery-over-time.png
   :alt: Cumulative delivery steps reach ten payloads for AIS and twelve for ASM.

   Cumulative first receipt of the six-byte payload from each MMSI.
   The plot shows 132–134 s, which contains all shore receipts in both runs.
   See :ref:`vdes-showcase-figures` for the plot commands.
