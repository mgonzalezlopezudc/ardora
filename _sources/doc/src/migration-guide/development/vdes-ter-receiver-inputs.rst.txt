Wiring terrestrial VDE data and bulletin receivers
==================================================

A ship decodes a bulletin but its active data radio goes to sleep.
In a custom ship or shore station, check the inputs to :ned:`VdeTerMac`.
During initialization the MAC follows its first two ``radioIn``
connections. Older stations used ``receiver[2]`` and ``receiver[3]``
inside the port.

For a standard :ned:`VdeTerRadioPort` and an incrementing
``radioIn++`` gate, use the following order.

.. list-table::
   :header-rows: 1

   * - MAC input
     - Port output
     - Listening path
   * - 0
     - ``receiveOut[2]``
     - Lower data radio
   * - 1
     - ``receiveOut[3]``
     - Upper data radio
   * - 2
     - ``receiveOut[0]``
     - First bulletin path
   * - 3
     - ``receiveOut[1]``
     - Second bulletin path

Trace each data connection back to the radio itself. The supplied
:ned:`VdesVessel` and :ned:`VdesShoreStation` already have this
wiring. The fixture role skips data radio lookup.
