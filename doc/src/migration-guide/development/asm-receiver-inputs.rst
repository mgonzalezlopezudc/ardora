Mapping ASM channel occupancy to receiving radios
=================================================

Suppose an application-specific message (ASM) arrives on ASM 2.
Which channel should the MAC mark busy? In older stations the
receiver's index inside the port decided the answer. :ned:`AsmMac`
now follows the input connection.

In a custom port, trace the path from the ASM 1 radio to
``receiveIn[0]`` and from the ASM 2 radio to ``receiveIn[1]``.
Compound gates can carry either path. Leave the transmitter and
sensitivity settings in place. Compare the result with
:ned:`AsmRadioPort`, which already uses this order.
