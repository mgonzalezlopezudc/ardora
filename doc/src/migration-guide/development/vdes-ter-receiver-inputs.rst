Wiring terrestrial VDE data and bulletin receivers
==================================================

.. image:: ../../chapter-art/photorealistic/data-before-bulletins.svg
   :alt: Connect data outputs 2 and 3 to the first two MAC inputs. Bulletin outputs 0 and 1 go to the following pair.

The ship just decoded the bulletin that tells it when to send. Its data
radio goes to sleep. How did the station hear anything?

Terrestrial VHF data exchange (VDE-TER) uses separate receivers for
bulletins and data. A good bulletin tells you very little about the wiring
of the data radios.

Check the inputs to :ned:`VdeTerMac` in a custom ship or shore station. During
initialization the MAC follows its first two ``radioIn`` connections to find
the data radios. Older stations used ``receiver[2]`` and ``receiver[3]``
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

.. figure:: data-radio-wiring.svg
   :width: 100%
   :alt: Outputs 2 and 3 feed the first two MAC inputs. Outputs 0 and 1 feed the remaining bulletin inputs.

   Trace the lower data radio first. It leaves the port on output 2 and reaches
   MAC input 0. Matching the two numbers would take you to a bulletin receiver
   instead.

Trace each data connection back to the radio itself. The supplied
:ned:`VdesVessel` and :ned:`VdesShoreStation` already have this
wiring. The fixture role skips data radio lookup.
