Mapping ASM channel occupancy to receiving radios
=================================================

Suppose an application-specific message (ASM) arrives on ASM 2.
Which channel should the MAC mark busy? In older stations the
receiver's index inside the port decided the answer. :ned:`AsmMac`
now follows the input connection.

Start at each radio in a custom port. Follow ASM 1 through any compound gates
to ``receiveIn[0]``. Follow ASM 2 to ``receiveIn[1]``. Compare your two paths
with :ned:`AsmRadioPort`, which already uses this order. Keep the existing
transmitter and sensitivity settings.
