Mapping ASM channel occupancy to receiving radios
=================================================

.. image:: ../../chapter-art/photorealistic/which-channel-is-busy.svg
   :alt: Channel occupancy follows the input connection. An ASM 2 packet on input 1 marks ASM 2 busy.

A ship hears an application-specific message (ASM) on ASM 2. If you swap
two receivers inside a custom port, should that suddenly make ASM 1 busy?

Older stations used the receiver’s index inside the port. :ned:`AsmMac` now
follows the input connection.

Start at each radio in a custom port. Follow ASM 1 through any compound gates
to ``receiveIn[0]``. Follow ASM 2 to ``receiveIn[1]``. Compare your two paths
with :ned:`AsmRadioPort`, which already uses this order. Keep the existing
transmitter and sensitivity settings.
