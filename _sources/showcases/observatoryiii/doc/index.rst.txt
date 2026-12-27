Autonomous Underwater Observatory III
=====================================

The fleet completed all 1,920 collection tasks. Shore received 99.7% of
the readings. Yet only **58.5% of the map was fresh** across the month.
How can all three statements be true?

A task ends when a collector returns and reports completion. An instrument
that has run out of energy stops producing readings. The delivery ratio
counts the observations that instruments produced. The map still needs
an estimate at every planned site, every 20 minutes, including silent sites.

Watch one confirmation go missing
----------------------------------

.. figure:: delivery.png
   :width: 100%
   :alt: Fusion Qtenv capture of the first observation on the wired link from the buoy to the shore.

   The buoy forwards a reading as soon as it accepts a complete copy.
   The collector still needs its own acknowledgment.

.. video:: retry.mp4
   :width: 100%
   :align: center

In this four-node INET experiment the instrument transmits at 1 s. The
104-byte frame takes 10.4 ms to transmit at 80 kbit/s and 100 ms to travel
150 m. The autonomous underwater vehicle (AUV) stores the reading until
2 s. The buoy receives it at 2.1104 s. The wired hop adds 7.65 microseconds.

The first acknowledgment is deliberately withheld. Watch the AUV send
again at 4 s. The buoy recognizes the source, boot epoch and sequence
number, checks that the bytes agree and answers the second attempt.
Only one copy reaches shore. A separate test closes the contact exactly
when the frame ends. In that case the receiver discards it.

Follow a warning across the bay
-------------------------------

:download:`Open the offline explorer <explorer.html>` in a browser.
Select **Auction · threshold · seed 0** and **Find warning**. Select a step to
move the clock. The site indices start at zero.

At 69,600 s, site 0 measures 16.084 °C. Reading 8 waits in the instrument
queue until the vehicle visits. It arrives on board at 76,036.259 s.
The AUV returns with the reading and the gateway accepts it at
76,422.986 s. Cellular service delivers bundle 15 at 76,423.044 s.
Shore raises a warning. Most of the delay occurred before collection.

**Failure 1. All three paths are down.** Choose **blackout** and the same
site and sequence. The reading reaches the gateway at the same time.
Cellular service fails, terrestrial VDE fails two seconds later, and
the satellite uplink fails another two seconds later. The gateway waits
ten minutes before trying again. Shore never sees the reading. Of the 352
observations generated that day, 224 expire and 128 remain pending at
midnight. With no detections, mean warning latency is undefined.

**Failure 2. The berth is still occupied.** In the separate four-vehicle
stall control, vehicle 0 starts charging at 914.969 s. Its lease expires at
1,634.729 s. Power stops, but the vehicle stays in the berth for another
400 s. The release message is lost. A physical clearance observation allows
the next reservation. Vehicle 3 starts charging at 2,153.452 s. Treating
lease expiry as physical departure would have admitted it too soon.

In the explorer, choose a charging visit to see the clearance calculation.
The position offset and the uncertainty allowance must each fit within
one third of the 1 m capture radius. The rest allows for movement since
the last fix. If a valid fix is unavailable, the controller refuses power.

Read the month-long result
--------------------------

The 512-site packet run used eight AUVs, two gateways and two berths.
It delivered 143,481 readings, expired 389 and ended with 48 pending.
Shore detected 29 of 30 constructed warm episodes and raised 14 unmatched
warnings. At the end, 477 instruments had depleted their batteries.
Sleeping alone at 36 microwatts costs 93.312 J in 30 days, against initial
stores of 92 to 114 J. Monitoring and radio use consume additional energy.

The closest modeled pass was about 4 cm between vehicle centres. The
simulation models point tracks and measures separation. It does not
avoid collisions or establish safe operation. The large deployment uses
packets with modeled link service times. The four-node recording above
shows the detailed radio and Ethernet experiment.

The depth map uses a survey near A Coruña. The daily gauge replay covers
June 1990. Temperatures, batteries, failures and vehicle tracks are
constructed scenarios. The interactive runs cover one day at 32 sites.
Compare policies at the same seed. The longer statistical comparison at
64 sites could not establish equivalence of the reduced model or a policy
ranking.

Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es. © Instituto Hidrográfico
de la Marina. For noncommercial use only. Unsuitable for navigation.
