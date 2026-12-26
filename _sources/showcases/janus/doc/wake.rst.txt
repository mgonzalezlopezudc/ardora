How long must a JANUS decoder stay awake?
=========================================

At 3.4 s a marker wakes the decoder. At 6.7 s the announcement arrives. At
7.4 s the decoder goes back to sleep, still waiting for two bytes of data.
Why weren’t four seconds enough?

Work backwards from the last bit the decoder needs.

On this 150 m link the marker, announcement and follow-up
``0x1234`` each occupy a complete JANUS baseline frame. The
announcement finishes at 6.7 s and the data at 10.0 s. A seven-second
hold from the marker extends to 10.4 s. A four-second hold ends at
7.4 s. Check the last decoded frame and the battery in both ARDORA
runs.

JANUS supplies the common acoustic frame format. The experiment gives the
first frame a special job. At the buoy, :ned:`JanusMac` models a low-power
detector that can recognise a marker while the decoder sleeps. The underlying
:ned:`JanusRadio` keeps listening. Check ``experimentWake`` at the MAC first,
then ``experimentDelivery`` at :ned:`JanusApplication`. A wake event alone
tells you nothing about whether the last frame fit inside the awake interval.

.. note:: Modeling scope

   This showcase uses three ordinary JANUS baseline packets to study decoder
   duty-cycling and battery trade-offs. It does not model standardized wake-up
   tones, contiguous JANUS cargo, or a hardware-calibrated modem.

Run the five wake controls from ``showcases/janus`` with the ARDORA
environment loaded:

.. code-block:: sh

   ardora --release -u Cmdenv -c WakeExchange -r 0
   python3 check-wake.py --mode release

Inspect the receiver’s ``experimentWake``, ``experimentAnnouncement`` and
``experimentDelivery`` vectors. Without competing traffic, the sender
listens for **2.2 s** and transmits for **1.1 s** per packet. Each frame
takes another **0.1 s** to cross 150 m of water. That travel time shifts
every arrival equally, so frames finish arriving 3.3 s apart.

.. figure:: janus-wake-timeline.svg
   :width: 100%
   :align: center
   :alt: Timeline of three JANUS frames completing at 3.4 s (marker), 6.7 s (announcement), and 10.0 s (0x1234), comparing the 3.36 s reservation window, 7 s WakeExchange hold, 4 s ShortWake cutoff, and 2.3 s BatteryLate startup delay.

   Timing of the three-frame exchange from the receiver's perspective. A frame
   decodes only if it fits completely inside a continuous ready/awake interval,
   so both sleeping early (``ShortWake``) and booting slowly (``BatteryLate``)
   break delivery for different reasons.

The sender's ``experimentRole`` is ``sender``. It sends once, using
``applicationData`` as a transaction ID unique among all senders in the
experiment. The synthetic user class is 255 with types 61, 62 and 63 for
the marker, announcement and follow-up. These are private fixture choices.
The marker carries the 16-bit ID. The announcement carries the same ID under
reservation index 18. The follow-up places the ID above a 16-bit unsigned
``experimentCargo``. Setting that parameter to -1 omits the follow-up.
The sink accepts only a matching value completed before reservation expiry.
Other traffic can delay access beyond the reservation and prevent delivery.

The receive-only MAC uses ``experimentWakeReceiver`` to gate delivery and
reservation processing. The simulated radio listens throughout the run.
``wakeProbability`` applies to markers that already passed reception and CRC,
so a missed detection differs from a radio loss. ``falseWakeTime`` injects
one spurious detection. An ordinary frame must fit entirely inside a
continuous awake interval. Overlapping and touching intervals merge.

.. list-table:: Seed 0 results over 12 s
   :header-rows: 1

   * - Configuration
     - Announcements
     - Deliveries
     - Awake (s)
     - Energy (J)
   * - ``WakeExchange``
     - 1
     - 1
     - 7
     - 0.705
   * - ``MissedWake``
     - 0
     - 0
     - 0
     - 0.012
   * - ``FalseWake``
     - 1
     - 1
     - 7
     - 0.705
   * - ``ShortWake``
     - 1
     - 0
     - 4
     - 0.408
   * - ``OverlappingWake``
     - 1
     - 1
     - 8.6
     - 0.8634

``FalseWake`` injects a detection at 4 s after a missed marker. Its timing
happens to cover both data frames. ``OverlappingWake`` extends a successful
detection at 3.4 s with a spurious one at 5 s. The receiver energy scalar
integrates the configured 100 mW awake and 1 mW detector powers over these
intervals. Both are illustrative total receiver powers. The five cases
above exclude switching costs, battery depletion and the transmitting node.

Startup and battery
-------------------

Run ``python3 battery/check.py --mode release`` from ``showcases/janus``.
The decoder now draws power from a dedicated energy store through
:ned:`SignalEpEnergyConsumer`. Startup occupies part of the awake interval.
A second detection extends an active interval without restarting the decoder.

.. list-table:: Receiver outcomes over 12 seconds
   :header-rows: 1

   * - Case
     - Startup
     - Announcement
     - Follow-up
     - Energy left
   * - Battery
     - 0.5 s
     - Yes
     - Yes
     - 0.245 J
   * - BatteryLate
     - 2.3 s
     - No
     - No
     - 0.065 J
   * - BatteryEmpty
     - 0.5 s
     - Yes
     - No
     - 0 J
   * - BatteryOverlap
     - 0.5 s
     - Yes
     - Yes
     - 0.0866 J
   * - BatteryInstant
     - 0 s
     - Yes
     - Yes
     - 0.285 J

In the first case, startup uses 200 mW for 0.5 s. Decoding uses 100 mW
for 6.5 s and the detector uses 1 mW for the remaining 5 s. That leaves
0.245 J of the initial 1 J. The late decoder misses the announcement while
starting. The smaller 0.45 J battery runs out after the announcement.
The instantaneous case uses a 3 mW detector. The energy demand scalar
``experimentReceiverEnergy`` can exceed the initial charge. Use
``decoderResidualEnergy`` to check depletion. This receive-only experiment
uses synthetic powers and an ideal detector after successful frame reception.
