Appendix D. Maritime radio channels and frequency allocations
==============================================================

A channel number identifies an assignment, not a guarantee of reception.
Check the transmit and receive frequencies, channel width, direction, time
and equipment configuration. For operational assignments and applicable
regional footnotes consult the current Radio Regulations and local authority.
The table is a guide to the book's examples, not an allocation plan.

.. list-table:: Selected VHF examples
   :header-rows: 1

   * - Channel or service
     - Frequency / bandwidth
     - Use in this book
   * - AIS 1
     - 161.975 MHz, AIS receiver bandwidth 25 kHz.
     - One of the two default :ned:`AisRadioPort` receive channels.
   * - AIS 2
     - 162.025 MHz, AIS receiver bandwidth 25 kHz.
     - The other default AIS receive channel.
   * - ASM channels
     - 161.950 and 162.000 MHz, modeled receiver bandwidth 16 kHz.
     - Dedicated application messages. Equipment still shares transmitter time.
   * - VDE-TER
     - Controlled duplex data uses 157.2375 MHz uplink and 161.8375 MHz downlink.
     - ``VdeTerControlled`` assigns duplex sessions. The autonomous peer example uses the upper data leg.
   * - VDE-SAT
     - Pair A uses 157.3125 MHz uplink and 161.9125 MHz downlink.
     - ``VdeSatDataTransfer`` uses Pair A. Visibility is not a grant or an acknowledgment.

These are centre frequencies. Bandwidth is not the distance between
centres. AIS 1 and AIS 2 are 50 kHz apart, while an ASM centre lies
25 kHz from a neighbouring AIS centre. Interference depends on the
model's spectra, overlap and receiver, not channel names alone.

A paired voice channel can have separate ship and coast transmit
frequencies. The worked channel 01 example has a 4.600 MHz separation.
A ship listening on its own transmit frequency can miss a shore reply.
See the channel table and footnotes in :doc:`Chapter 7 <../users-guide/radio-services>`
and service-specific configurations in :doc:`Chapter 10 <../users-guide/ch-vdes>`.
The primary VDES specification cited there is `ITU-R M.2092-2
<https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf>`_.

The terrestrial data centres and the bulletin channels at 157.200 and
161.800 MHz come from ``VdeTerSlotMap.cc``. ``VdeTerControlled`` in
``examples/vdes/omnetpp.ini`` selects duplex operation, and its session
map chooses the lower leg for uplink and upper leg for downlink. The
autonomous example instead uses an upper-leg peer map. These directions
therefore describe the named modes, not every possible allocation.
``VdeSatRadioPort.ned`` defines Pair A receiver tuning by station role.
Its optional shared-band receivers use 157.2625 MHz at the satellite
and 161.8375 MHz at the ship. Inspect the active configuration and MAC
resource map before deciding which transmitter owns a particular burst.
