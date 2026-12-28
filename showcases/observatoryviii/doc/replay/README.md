# Replay one disrupted contact in Qtenv

The [20.2-second silent video](replay.mp4) compares the same simulated
patch on day 5 with an acoustic receiver alone and with the receiver
plus emergency satellite service. Inspect [gateway admission](collection.png),
[shore confirmation](confirmation.png) and [the final counts](delivery.png).
The view uses Qtenv with Qt Fusion style and the Fusion standard palette.

From the project root, activate OMNeT++ 6.5 with Qt 6 development files
and run the following commands. Start the simulation if Qtenv prompts
for initialization. The first command opens the interactive view. The
second regenerates the captures and film using offscreen Qt and FFmpeg.

~~~bash
source ./setenv
showcases/observatoryviii/doc/replay/open.sh
showcases/observatoryviii/doc/replay/capture.sh
~~~

The [extract](../../../../audit/ocean/viii/replay.csv) contains receipt
minutes, instrument identities and selected witnesses. Arm 0 has only
the acoustic receiver. Arm 1 adds satellite service. Points 0, 1 and 2
are local, gateway and shore. The replay clock advances by a tenth
of a minute per frame. Only recorded whole-minute arrivals update the
counts. The Qtenv simulation remains at initialization and lines show
the service relationship. The positions are a grid diagram. No native
packet trajectory or fractional-minute delivery is inferred.
