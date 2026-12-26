Communication above and below the waterline
===========================================

.. image:: ../chapter-art/users-guide/at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A fishing boat broadcasts its position above a seabed sensor. The radio signal stays above the waterline.

From the deck you can hear ships several kilometres away on the radio. A
temperature sensor is just 15 metres below the hull, well beyond the reach
of that same radio. How do you get a reading across those last few metres?

The instrument can send a sound pulse, flash a light or wait for a vehicle
to collect the reading. For the acoustic link, a side view of the sensor
and buoy gives you enough information to predict the travel time. To
predict when the buoy can forward the packet, you also need to know how
long the sensor takes to send it.

Why change links at the surface?
--------------------------------

The ship's antenna sends electromagnetic waves through air. Seawater
conducts electricity. At the very high frequencies (VHF) used by
marine radio, currents induced in the water dissipate energy rapidly.
The instrument needs another way to reach the surface.

Imagine recovering that temperature reading. A **mooring** holds the
instrument in place with a line and an anchor. You could run a cable
up the line to a buoy. But what if the crew also needs readings from
a vehicle that swims freely past the mooring?

Three ways to cross the water
-----------------------------

**Sound carries a pressure disturbance.** A transmitting transducer
vibrates the water. A hydrophone, the underwater counterpart of a
microphone, converts pressure fluctuations back into an electrical
signal. A buoy can carry a hydrophone below the surface and a radio
antenna above the waves. It acts as a **gateway** when it takes the
reading out of one packet and sends it on using another service.

Sound can reach far enough for widely separated instruments to talk.
The price is time. At 1,500 m/s a signal takes one second to travel
1.5 km. Even an instantaneous reply would take another second to come
back. A distant transmitter can therefore be active while the local
hydrophone still hears silence. Remember this when you meet
:doc:`carrier sensing <ch-underwater>`.

**Light can move many bits during a short encounter.** Water passes
some wavelengths more readily than others. In clear water a blue-green
beam can carry a burst of data to a nearby vehicle. Suspended particles
scatter light out of the beam, and a pitching vehicle can turn its
receiver away. A beam wide enough to tolerate more pointing error
spreads the same power over a larger area. A vehicle might use sound to
arrange a rendezvous and light to download a stored survey. See the
`Woods Hole hybrid modem demonstration
<https://www.whoi.edu/press-room/news-release/nereus-optical-modem/>`_
for an example at sea.

**A vehicle can carry the bits itself.** An autonomous underwater
vehicle (AUV) can collect readings, store them and surface later to
transmit by radio. Imagine that it visits every hour and empties the
sensor's queue in seconds. A sample taken just after departure waits
almost an hour. Even doubling the download rate would barely change
its age at shore. Moving the visit closer to sampling time could.

Read a cross-section of the sea
-------------------------------

A chart gives horizontal position. Sound travels in three dimensions.
In the tutorial the buoy is 20 m from the sensor horizontally and the
sensor sits 15 m below the surface. The straight path is the hypotenuse
of a right triangle, so its **slant range** is
:math:`\sqrt{20^2 + 15^2} = 25` m.

.. figure:: slant-range.svg
   :width: 100%
   :alt: A 20 m horizontal separation and a 15 m depth difference give 25 m slant range. Moving directly over the sensor leaves a 15 m vertical link.

   Move the buoy directly over the sensor. On a chart the markers now
   coincide. In the water the signal still travels for 10 ms at 1,500 m/s.

Depth increases downwards. With the vertical axis pointing up, depth
equals the surface height minus the instrument's height. A seabed map
gives **bathymetry**, the shape of the bottom. Over a 40 m bottom an AUV
at 15 m depth has 25 m of clearance directly below it. Hold depth
constant as the bottom rises to 20 m and only 5 m remain. A controller
following the bottom would have to change depth.

The straight line is a first estimate. Temperature and pressure change
sound speed with depth, bending the path. Reflections from the surface
and seabed can bring several copies of a signal to one hydrophone.
The :doc:`link chapter <ch-acoustic>` explains which of
these effects enter a simulation.

Propagation time and frame duration
-----------------------------------

Predict the first result of the tutorial. Suppose the sensor starts a
frame at 1 s. The sound takes 25 / 1,500 = 0.0167 s to travel to the
buoy. That puts the **start** of reception at 1.0167 s. The receiver
still needs the rest of the frame.

* The application supplies 48 bytes. The simulated protocols and modem
  add 63 bytes. Sending 111 × 8 bits at 10,000 bit/s takes 88.8 ms.
* A 100 ms preamble lets the receiver detect and synchronize with the
  transmission. The transmitter occupies the channel for 188.8 ms.
* The trailing edge takes the same 16.7 ms to travel. The complete
  frame arrives at about **1.2055 s**, a delay of **205.5 ms**.

.. figure:: arrival.svg
   :width: 100%
   :alt: The sensor sends a preamble from 0 to 100 ms and frame bits until 188.8 ms. Both intervals shift by 16.7 ms at the buoy, ending at 205.5 ms.

   Times are relative to the start of transmission. The sensor is still
   sending when the buoy begins receiving. Add the travel time once to
   the total time on the channel.

.. admonition:: Moving the buoy or increasing the bit rate

   Which change saves more time here? Moving directly overhead saves
   6.7 ms. Doubling the bit rate saves 44.4 ms if the preamble stays
   fixed. Neither change could save a second on this link. If you see a
   delay of several seconds, look for a queue, a retry or a longer path.

What happens above the surface?
--------------------------------

A ship sends a short position report so that other vessels and coast
stations can maintain a **track**, a history of where the ship was
observed. These broadcasts share radio channels. A common time grid
lets ships announce future transmissions. Each listener builds its own
picture from the announcements it heard. Two stations can agree on
the time and disagree about which slots are free.

A buoy uploading sensor data has a different problem. A terrestrial
radio link depends on antenna heights and the path over the sea.
Farther offshore, the buoy might use a satellite in low Earth orbit
(LEO). The satellite moves across the local sky. The interval in which
it is visible is a **pass**. Discovering the service and obtaining
permission to transmit may consume part of that interval.

Suppose the first reading reaches the buoy at 1.2055 s and a shore
link opens at 10 s. The reading has already waited about 8.8 s at
the buoy. If it was sampled at 1 s, it is now **9 s old**. A second
sample taken at 7 s could arrive in the same transfer and still be
six seconds fresher. These times combine a tutorial link with an
illustrative wait. Later tutorial steps change the underwater geometry.

The sensor and buoy in ARDORA
--------------------------------

OMNeT++ advances a simulation clock from event to event. INET supplies
the network stack. ARDORA adds the underwater interface and medium.
Open ``Step1AcousticLink`` in ``tutorials/maritime``. Its network
description (NED) connects the nodes. The ``Step1`` configuration
in ``omnetpp.ini`` supplies these settings.

.. code-block:: ini

   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 10kbps
   *.sensor.app[0].messageLength = 48B
   *.buoy.app[0].typename = "UdpSink"

The sensor passes 48 bytes to the protocol stack. The
:ned:`AcousticInterface` on each node sees a larger frame by the
time the headers have been added. Look for the first arrival at
``buoy.app[0]`` about **205.5 ms** after the sensor starts.
The animation speed has no effect on the event timestamps.

Follow :doc:`/install` and :doc:`Step 1 </tutorials/maritime/doc/index>`
to check the prediction. Keep a log with four columns for each
reading. Enter the sampling time and buoy arrival first. Leave
departure from the buoy and acceptance ashore blank until Step 2
adds those events. To see what can go wrong before the second
column, continue to :doc:`reception`.
