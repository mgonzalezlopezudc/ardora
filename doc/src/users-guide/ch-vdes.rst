.. _vhf-data-exchange-system-vdes:

10. The VHF Data Exchange System (VDES)
=======================================

.. image:: ../chapter-art/users-guide/ch-vdes.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey ship transmits to a passing satellite while a coastal radio station stands within sight.

A ship has permission to upload part of a survey file to a satellite. Its
next position report is due in the same slot. Both frequencies are clear.
On board the ship, there’s just one transmitter.

The **VHF Data Exchange System** (VDES, ITU-R M.2092) has four services
that can share a transmitter. During a satellite pass, how much time does
the ship actually get to send data? Check the channel assignments in
ARDORA, then compare when the file arrives with when the sender learns of
its delivery.

In :doc:`Chapter 9 <ais-access>`, position broadcasts helped nearby stations build a
picture of vessel traffic. VDES retains AIS and provides additional
channels for application messages and data exchange. These services
share equipment and may share spectrum, so access to one service can
depend on commitments made to another.

Services on a common transmitter
--------------------------------

* **Automatic Identification System (AIS)** broadcasts identity and
  position reports.
* **Application-Specific Messages (ASM)** carry short binary messages
  on dedicated channels, including messages for vessels in a geographic area.
* **Terrestrial VHF Data Exchange (VDE-TER)** carries scheduled two-way
  traffic between ships and shore or between peers beyond shore coverage.
* **Satellite VHF Data Exchange (VDE-SAT)** connects ships to low-Earth-orbit
  satellites during a pass.

Consider two requests at the same instant. A position report has a
slot on one frequency and a data upload has a grant on another. A
receiver tuned to either frequency might hear a clear channel. Can
one transmitter send both bursts? This is a conflict **on the ship**.
A collision **at shore** would instead involve signals arriving together
in the same listening band. Look for different evidence in each case.

.. figure:: maritime/vdes-harbor-scenario.svg
   :width: 100%
   :align: center
   :alt: Coastal and offshore VDES scenario showing a coastal VdesVessel inside a VdesShoreStation VDE-TER bulletin zone, an offshore VdesVessel using autonomous VDE-TER and VDE-SAT Pair A, and a passing LEO VdesSatellite within 3,000 km slant range.

   Start with the vessel near the coast. It can hear the shore
   station's schedule. Now move offshore. A ship can still talk to
   a neighbour even when shore has disappeared below the horizon.
   A passing satellite can offer another path. In :doc:`the satellite chapter <satellite>`
   you will check how much of a pass the ship can actually use.

.. figure:: maritime/vdes-architecture.svg
   :width: 100%
   :align: center
   :alt: The ship plans AIS first, then ASM, terrestrial VDE and satellite VDE. The satellite link has a 3,000 km slant range limit in this model.

   Read the four services on the left in planning order. Now look
   at the ship’s coordinator on the right. If an AIS request arrives
   while the ship is uploading data over VDE-TER, the upload finishes
   its current burst. The 3,000 km limit applies to the sloping path
   from the ship to the satellite.

Who may use a channel?
----------------------

Suppose a port broadcasts a notice to vessels inside a harbour.
A ship outside the selected area may still receive enough radio
power to decode the message. **Geographical multicast** uses position
to decide which receivers should act on it. Radio coverage decides
who can hear it in the first place.

Why move a message off AIS? Consider the 100 ships in
:doc:`Chapter 9 <ais-access>`. Give each ship one extra two-slot AIS broadcast per
minute. Demand rises from 600 to 800 slots. Moving those broadcasts
to ASM returns 200 slot opportunities to AIS. It still costs the
ship time on its transmitter. The number of ASM slots depends on
the selected format.

Suppose a ship has a survey file to upload. Before sending the file,
it needs to learn where to ask for capacity. A **bulletin** is the
shore station's periodically broadcast map of the local service.
A **grant** assigns specific transmission resources to a request.
Hearing the map lets the ship ask. Receiving a grant tells it when
and where it can send.

A grant tells us nothing yet about delivery. For an addressed
transfer, the data and the receiver's acknowledgment use
separate transmissions. If the acknowledgment is delayed or lost,
the receiver and sender can temporarily have different knowledge of
the transfer. The rate-adaptation example below measures both times.

VDES modelling in ARDORA
------------------------

The model separates the propagation path from the equipment
on each ship. Start with one vessel and one coast station. Add
a satellite once you can identify a terrestrial grant in the log.

Use :ned:`VdesVessel` for ships synchronized directly to Coordinated
Universal Time (UTC) and :ned:`VdesShoreStation` for coast stations.
Give each a unique Maritime Mobile Service Identity (MMSI), a mobility
module and the same time origin. Connect them through a geographically
referenced :ned:`VdesRadioMedium`. Legacy AIS stations can share it.

To see all three coastal services operating simultaneously in a single 3D Qtenv
scene, open the :doc:`North Light showcase
</showcases/maritime-osg-vdes/doc/index>`. Use :ned:`VdesOsgVisualizer` to distinguish
over-the-air radio reception from application delivery at an addressed station.

Choosing a configuration
~~~~~~~~~~~~~~~~~~~~~~~~

The examples below combine services on one ship. Start in
``examples/vdes`` for data exchange or ``examples/ais`` for the
position-report baseline. The priorities describe the model's
transmitter planning order. ITU-R M.2092-2 groups both VDE services at one
priority. The model also orders terrestrial ahead of satellite VDE. A
transmission already in progress runs to completion.

Read the frequencies in :doc:`Chapter 7 <radio-services>` as channel centres.
The widths below describe the bands over which the model collects
power. A terrestrial data lane is a resource the shore scheduler can
assign. A satellite channel pair provides an uplink from the ship
and a downlink to it.

.. list-table:: Comparing the four VDES services at a glance
   :header-rows: 1
   :widths: 16 20 26 18 20

   * - Service
     - Priority & channel
     - Typical payload & delivery
     - Coverage
     - Starting config
   * - **AIS**
     - Priority 1 (25 kHz)
     - Periodic position reports and optional Message 8 binary broadcasts
     - Coastal / ship-to-ship VHF
     - ``MixedFleet`` (``examples/ais``)
   * - **ASM**
     - Priority 2 (16 kHz)
     - Short binary broadcasts, addressed, or geographical multicasts
     - Coastal / ship-to-ship VHF
     - ``AisAsmOffloading``
   * - **VDE-TER**
     - Priority 3 (coastal lanes)
     - Short data or allocated segments (up to 65,535 B addressed and 3,006 B broadcast)
     - Shore-controlled or autonomous peer VHF
     - ``VdeTerControlled``, ``VdeTerAutonomous``
   * - **VDE-SAT**
     - Priority 4 (Pair A / Pair C)
     - Short messages (1 B up / 23 B down) or data segments with selective acknowledgments for addressed traffic
     - Open ocean via LEO pass (≤ 3,000 km slant)
     - ``VdeSatAccess``, ``VdeSatDataTransfer``

In ``AisAsmOffloading``, ``ship[0]`` submits the same six bytes,
``HARBOR``, at 132 s in both runs. Follow those bytes to shore.
In run 0 (``offload=false``) look for ``Received Message 8`` at
``shore.aisApp`` at about 132.658 s. In run 1 look for
``Received ASM Message 2`` at ``shore.asmApp`` at about 132.639 s.
Both logs end with the same hexadecimal payload, ``484152424f52``.
The second run frees an AIS slot. The small timing difference in
this pair of runs does not establish that ASM is generally faster.

.. figure:: maritime/vdes.webp
   :width: 95%
   :alt: Three vessels share the coverage of a terrestrial station and a satellite.

   In ``SharedChannelsWithAllocation`` (run 1) in ``showcases/vdes``, ship
   1 still owes a satellite acknowledgment when the coast station assigns
   an overlapping terrestrial resource. The two schedules compete for the
   same uplink band.

Moving application traffic from AIS to ASM
------------------------------------------

Use ``AsmSocket`` for a broadcast, an addressed message or a
geographical multicast. A mobile station can follow its configured
``fixedSchedule``. On shore the schedule also advertises fixed access
TDMA blocks. A ship that decodes the reservation excludes those slots
from its own autonomous choices. As in the AIS example, the ship
listens for a minute before starting autonomous access.

Compare the noise powers at the two receivers. The ASM model
integrates a flat noise spectrum over **16 kHz** and the AIS model
over **25 kHz**. At the same noise density the ratio is 16/25,
about 1.94 dB less noise in the ASM band. This calculation alone
cannot predict the success of either packet.

The ASM receiver tests the signal-to-noise-and-interference ratio
(SNIR) against a threshold. The physical layer modes determine
capacity and burst duration. They omit forward error correction,
interleaving, scrambling (including in uncoded modes) and baseband
modulation. Waveform conformance with M.2092-2 Annex 3 §3.7 and
analogue interactions between nearby radios remain outside the model.

.. admonition:: An AIS report falls due during an ASM transmission

   The equipment coordinator considers known AIS commitments when it
   plans ASM transmissions. Suppose a new AIS opportunity arises
   after the ASM burst starts. Only one transmitter can be active.
   The coordinator lets ASM finish and records the overlapping AIS
   attempt as a conflict. For a reception during a local transmission,
   inspect the co-site loss policy. The examples use the conservative
   profile and record receive conflicts separately.

Does a busier harbor change the answer?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``CongestedHarbor``, twelve vessels each submit ``HARBOR`` once.
The first submits at 132 s and the others follow at 25 ms intervals.
Before running the pair, decide what you want to improve. Will more
messages reach shore, and will the same vessels see shorter delays?

From the ARDORA root with the release environment active, run both
pairs. The script counts each sender once at shore, ignoring copies
received by other vessels. It measures delay from that vessel's scheduled
submission to delivery at the shore application.

.. code-block:: bash

   cd examples/vdes
   work=$(mktemp -d)
   for scenario in AisAsmOffloading CongestedHarbor; do
       for run in 0 1; do
           ardora --release -u Cmdenv -c "$scenario" -r "$run" \
               --result-dir="$work/$scenario-$run" \
               > "$work/$scenario-$run.log" || exit 1
       done
       python3 offloading.py "$scenario" "$work/$scenario-0.log" "$work/$scenario-1.log"
   done

With seed set 1, shore received **9 of 12** messages on AIS and
**10 of 12** on ASM. Compare the sender lists. Vessels 009 and 010
appear only on ASM, while 011 appears only on AIS. Vessel 006 is
absent from both. The net gain of one therefore hides three changes
in who reached shore.

Now find 244001012. Its submission time was 132.275 s, so its AIS
arrival at 132.738 s took about 463 ms. On ASM the same message took
871 ms. Comparing only the totals would conceal this longer wait.
One seed shows how the outcomes can differ. To estimate how often
they differ, repeat both runs with the same sequence of seed sets
and compare delays for vessels heard in both runs.

Terrestrial VDE (VDE-TER)
-------------------------

In ``examples/vdes``, follow a transfer through four events. Find the
bulletin, the ship's request, the shore grant and the first data burst.
A wait before the first burst can dominate a short transfer even on a
strong link. To use the service, set ``enableTer = true`` and give all
stations the same ``utcEpochSeconds`` at or after 1 January 2000.

* Inside an active shore service area, ships follow the decoded bulletin map
  and request channel grants from shore.
* Outside any active service area, ships use a shared plan for
  peer-to-peer exchanges on the higher-frequency part of the paired
  channels. This is the **autonomous upper-leg map**.
* Throughout a data-band transition, both bulletin receive chains stay active
  so the vessel can keep listening for shore advertisements.

When two coastal service areas overlap, a vessel stays locked to its currently
selected shore station. What if the bulletin expires while the ship is still in the overlap?
Terrestrial data access stops. It resumes when the same shore station sends a
fresh usable bulletin or when the ship leaves the overlap and selects another
station. When laying out multi-shore coastlines,
assign adjacent shore stations **disjoint bulletin frames, announcement
slots, and assignable data lanes** to avoid conflicts between those
stations' planned resources. Other transmissions can still cause interference.

Applications interact with VDE-TER through ``VdeSocket``.

* ``VdeSocket::sendShortData()`` sends compact, low-latency short messages.
* ``VdeSocket::sendSegment()`` requests capacity to send a data segment.
  Addressed segments carry up to **65,535 application bytes** across multiple
  fragments. Broadcast segments fit within one assigned frame of up to
  **3,006 bytes**.
* ``VdeSocket::sendExpeditedDownlink()`` submits an addressed segment at
  a terrestrial shore station. The allocator considers eligible expedited
  transfers before ordinary queued segments. It preserves arrival order
  among equally eligible requests in each class. This local policy leaves
  active grants and the over-the-air format unchanged. See the
  :doc:`warning recovery example <maritime-services>`.
* A shore-controlled ship-to-ship segment traverses two independent links via
  the shore station. The sending ship receives the completion status of the
  first hop, while shore records the outcome of the relay hop.

Set ``shore.terMac.duplex`` to advertise the two-leg terrestrial resource map,
and enable ``adaptiveMode = true`` on both participating MACs to activate
functional **Link ID 17 and 19** rate switching based on receiver feedback.
Because the radio model uses occupied symbol counts, flat scalar bands, and
functional SNIR thresholds, quantitative absolute error-rate predictions
require externally calibrated link curves.

Measure the effect of rate-adaptation feedback
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A receiver that decodes a burst with margin can recommend a faster
transmission mode. If the new mode puts more bits in the same airtime,
fewer allocations may be needed. That gain depends on the feedback
arriving while there is still data to schedule. A short transfer
might finish before the first recommendation can help it.

In ``VdeTerRateAdaptation``, ``ship[0]`` offers 16,000 bytes to shore.
Shore later offers 15,000 bytes to ``ship[1]``. Keep each direction’s payload fixed. Run
the configuration from ``examples/vdes`` with feedback disabled and enabled.

.. code-block:: sh

   for mode in false true; do
       ardora --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

The ship submits its 16,000-byte upload at 35 s. With feedback
disabled, shore receives the segment at 54.613 s. With adaptation,
it arrives at 45.013 s. The ship saves **9.6 s** on delivery.
Its total time to confirmation falls by the same amount. The
return message takes an extra 0.480 s in both runs.

Why does the return path matter?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Reverse direction. At 82 s shore submits 15,000 bytes to another
ship. Predict the time saved at the sender from the time saved at
the receiver, then compare the two rows.

.. figure:: maritime/grants.svg
   :width: 100%
   :alt: In the fixed downlink the ship receives after 13.733 seconds and shore gets confirmation at 13.893. With adaptation those delays are 9.733 and 11.493 seconds.

   Both bars start when shore submits the data. The ship has the
   complete segment at the green marker. Shore learns of success
   at the end of the orange interval.

.. admonition:: The four seconds that save only 2.4 seconds

   The data reach the ship **4 s sooner**, yet shore learns of success
   only **2.4 s sooner**. The final acknowledgment needs its own
   transmission opportunity. The return wait grows from 0.160 to
   1.760 s and absorbs 1.6 s of the gain. Compare the paired runs in
   the :doc:`adaptation showcase </showcases/vdes/adaptation/doc/index>`.
   A recommendation can change a future assignment. A burst already
   under way keeps the format it started with.


A Coruña — When can the ship use the berth?
-------------------------------------------

Return to the first row in your notebook. A request for berth status
leaves the application at 245 s. The ship gets a radio acknowledgement
at 251.066 s. Would you mark the berth as ready?

.. video:: /showcases/vdes/coruna/doc/coruna-packets.mp4
   :width: 100%
   :playsinline:
   :alt: A ship reports its position, requests berth information and receives a radio acknowledgement followed by the answer.

Pause at **0:26** of the clip. The station has acknowledged the
request. Play to **0:35** to read the reply. Its text reaches the
ship at 405.146 s, about **154.08 s after the acknowledgement**.
Where did those 154 seconds go? In ``showcases/vdes/coruna/omnetpp.ini``
the request and answer have independent send times. Shore sends at
405 s even if the request never arrives. The interval illustrates
what the crew sees. It cannot measure how long a port takes to
process a request.

Open the :doc:`arrival replay </showcases/vdes/coruna/doc/index>`
and follow the acknowledgement in the other direction. Shore learns
that its answer arrived at 408.826 s. If you measured only the last
confirmation, you would overstate the crew's wait by 3.68 s.

Chart © Instituto Hidrográfico de la Marina. Noncommercial use only.
Unsuitable for navigation.

Exercises and sources
---------------------

1. A fleet sends 600 AIS slots per minute and adds 100 two-slot
   broadcasts. How many slots does the added workload require? Moving
   it to ASM removes **200 AIS slots per minute** but does not remove
   its use of the shared transmitter.
2. A grant and an AIS report fall in the same interval on separate
   frequencies. Inspect the equipment decision and actual radio start
   before looking for a collision at shore. An admitted burst already
   in progress finishes even if a higher-priority opportunity arises.
3. Run the fixed and adaptive examples above. Check the ship's receipt
   and shore's confirmation separately. The downlink receipt improvement
   is 4 s while confirmation improves by 2.4 s in these runs. If your
   results differ, check the selected configuration, run number and both
   MACs' ``adaptiveMode`` settings before attributing the difference to
   the radio path.

The primary specification is `ITU-R M.2092-2
<https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf>`__. The
`model coverage and limitations
<https://github.com/mgonzalezlopezudc/ardora/blob/main/doc/project/evidence/model/vdes/coverage.md>`__
identify verification evidence and gaps. These experiments show the
implemented packet-level behavior, not calibrated field performance.

When will a satellite answer?
-----------------------------

.. _geometry-and-duration-of-a-satellite-pass:
.. _how-much-of-a-pass-can-you-use:
.. _where-do-those-510-seconds-come-from:
.. _satellite-access-and-bulletin-acquisition:
.. _multi-satellite-leo-constellations-and-pass-handovers:
.. _detecting-the-start-of-a-bulletin:

:doc:`Follow the first bulletin, the usable pass and the handover <satellite>`.
