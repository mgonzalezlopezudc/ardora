Collecting observations across the Ría de A Coruña
==================================================

Two instruments measure temperature at the same instant and share
one acoustic receiver aboard *Mar de Lúa*. At **07:53** each can
reach the ship alone. When they transmit together, both readings
disappear. Delaying transmission at EPCO by **two seconds** saves
both readings. Over the whole voyage, the shore application receives
**12 of 14** readings instead of **6 of 14**.

.. video:: coruna-collection.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Compare the two arrival intervals at the ship, the breakwater control and the VDE queue as Mar de Lúa passes E4CO and EPCO.

The 81-second video opens with the two bursts overlapping at the ship.
At **0:09** it replays the same measurements with the delay. At
**0:31** it returns to the start of the voyage to show why two readings
still go missing. At **0:52** follow the records into the ship’s queue.

Open the :download:`interactive replay <../collection.html>` in a browser.
It starts during the overlap. Select **EPCO +2 s** to switch runs at
the same instant. Select **07:53** to play that pair again. The buttons
give minutes and seconds since 08:00 UTC. Both cards measure elapsed
time from the instant the pair was sampled.

The ship follows the route from :doc:`Listening beneath A Coruña <index>`
for 15 minutes. E4CO and EPCO each produce seven readings. The ship
forwards each decoded record to the port by terrestrial VHF Data
Exchange (VDE-TER). The upper counters give the totals **at the end
of each run**. The lower counter advances as the shore application
receives each record.

.. list-table:: Unique observations delivered to the shore application in run 0
   :header-rows: 1

   * - Configuration
     - EPCO hold
     - Breakwater
     - E4CO
     - EPCO
     - Total
   * - ``Together``
     - 0 s
     - Present
     - 3/7
     - 3/7
     - **6/14**
   * - ``Staggered``
     - 2 s
     - Present
     - 7/7
     - 5/7
     - **12/14**
   * - ``NoWall``
     - 2 s
     - Removed
     - 7/7
     - 7/7
     - **14/14**

Why both readings disappear at 07:53
------------------------------------

Select **Together** and **07:53**. The two coloured bars show when
sound reaches the ship. The direct paths at transmission are 583.5 m
from E4CO and 856.0 m from EPCO. At 1,500 m/s the ship hears E4CO
after 389 ms and EPCO after 571 ms. Each burst lasts 932 ms. The
182 ms head start leaves 750 ms of overlap.

.. figure:: coruna-bursts.svg
   :width: 100%
   :alt: Overlapping reception intervals from 0.571 to 1.321 s become two separate intervals when the EPCO transmitter waits two seconds.

   The striped interval is the time both signals are present at the
   receiver. With the two-second hold, E4CO finishes 1.246 s before
   EPCO arrives. The ship has moved a little during the hold.

The two cards give different reasons for the losses.

* **EPCO · Modem occupied.** The modem is already receiving E4CO
  when EPCO arrives. It misses the start of EPCO’s frame.
* **E4CO · Below 3 dB.** The later signal still adds interference.
  The receiver requires the ratio of signal power to noise plus
  interference (SNIR) to stay above 3 dB throughout the burst. The
  minimum drops from 27.62 dB with E4CO alone to **2.90 dB**.

.. figure:: coruna-overlap.png
   :width: 100%
   :alt: Qtenv shows the E4CO frame with a minimum signal ratio of 1.949 and hasBitError set to true.

   Stop before event **6100** in ``Together``. At 474.321 s the radio
   hands the 92-byte frame to the link layer with ``hasBitError = true``.
   The ACK at 294.266 s on the chart belongs to an earlier reading.

Expand ``tags → SnirInd``. Qtenv displays the minimum as a linear
power ratio, 1.949. To compare it with the 3 dB threshold, take
ten times its base-10 logarithm. The result is **2.90 dB**. The high
average cannot compensate for the dip.

Switch to **EPCO +2 s** (the ``Staggered`` configuration). Both
instruments still measure at 473 s. EPCO now transmits at 475 s.
The ship decodes E4CO after 1.321 s and EPCO after 3.499 s.
The shore application receives them after 1.933 s and 4.199 s.
The second age includes the two seconds the packet spent at EPCO.

.. figure:: coruna-staggered.png
   :width: 100%
   :alt: The Qtenv inspector shows the same E4CO reception interval with a minimum ratio of 577.93 and hasBitError set to false.

   In ``Staggered``, stop before event **6163**. The same E4CO burst
   starts at 473.389 s and ends at 474.321 s. Its minimum ratio is now
   577.93, or 27.62 dB, and ``hasBitError = false``. The receiver is
   free when EPCO arrives at 475.567 s.

Select **10:05** and return to **Together**. Now EPCO is closer. Its
signal arrives first and its minimum SNIR stays at **4.6 dB**, above
the threshold. The ship decodes EPCO despite the overlap and misses
the later E4CO burst.

Why two readings still go missing
---------------------------------

Select **00:33**, then compare **EPCO +2 s** with **+2 s · No wall**.
Repeat at **02:56**. In each case the direct path from EPCO crosses
the breakwater. The acoustic model treats it as a solid obstacle.
Removing only that obstacle lets both readings reach shore. The
breakwater stays visible on the chart in both runs. The modelled
wall affects only sound.

In two further runs, ``E4coOnly`` and ``EpcoOnly``, the ship delivers
seven and five readings respectively with the wall present. Those
runs isolate each link. The staggered run recovers all twelve
observations that could reach the ship individually.

Why a decoded reading can still wait
------------------------------------

Select **04:46** and **EPCO +2 s**. Pause at **Decoded** on EPCO’s
card. The ship has both readings, yet only E4CO has a radio request
pending. The gateway allows one outstanding request. EPCO must wait
for the ship to receive the radio acknowledgement (ACK) for E4CO.

.. figure:: coruna-queue.svg
   :width: 100%
   :alt: Both stations sample at 286 seconds. EPCO waits two seconds at the sensor and another 4.504 seconds at the ship between decoding and the acknowledgement of E4CO.

   Read the two rows from the same start time. EPCO spends 2 s at
   the sensor and **4.504 s** in the ship’s queue. The dots mark
   delivery to the application. Each radio request stays open a little
   longer, until the ACK arrives.

Select **Ship ACK** on E4CO’s card and compare it with **Submitted**
on EPCO’s card. Both read **+8.266 s**. The shore application received
the first record at +7.999 s. The second arrives at +8.853 s.

.. figure:: coruna-submission.png
   :width: 100%
   :alt: At 294.266 s Qtenv shows the ACK from shore and the next VDE request with byte 4 of the payload highlighted as 43.

   Stop before event **3372** in ``Staggered``. The chart shows the
   first ACK at 294.266 s. The next event carries a new 41-byte
   payload to ``ship.terMac``. Expand ``payload[41]``. Indices 1 through
   4 encode the source identifier. Read ``0, 0, 0, 43`` for EPCO.
   E4CO uses 42.

The same effect occurs near EPCO at **13:12**. Its sound takes
only about 56 ms to reach the receiver, yet the reading waits
3.278 s in the gateway. At **14:40** the two scheduled bursts have
only about 203 ms of clear time between them. The two-second hold
works for these samples, speeds and frame lengths. Treat it as an experiment
setting for this route.

Which parts are measured?
-------------------------

The `IEO RADIALES inventory <https://www.seriestemporales-ieo.net/documentos/mapas/tabla_radiales-ieo.pdf>`_
lists E4CO at 43.363° N, 8.370° W and EPCO at 43.364° N, 8.386° W.
These are sampling locations. The acoustic installations, readings
and ship are fictional. The scenario puts the transmitters 15 m and
3 m below a flat surface and the ship's modem 2 m below it.

The inventory lists depths of 22 m and 5 m. The
`IHM ES400412 grid <https://cdihm.cnig.es/CentroDescargasIHM/detalleArchivo?sec=2066>`_
gives 20.64 m and 9.52 m at the published coordinates. The discrepancy
at EPCO matters in this shallow area. Coordinates are rounded, and
the reference levels may differ. The cause is unknown. The instrument
depths fit both sets of values. The cross-sections use the grid.
Each shows the current horizontal separation from the ship and
rescales independently. The simulation includes the vertical
separation and fixes the path when each transmission starts.

The ideal obstacle follows the breakwater on the chart. Its 30 m width,
top 4 m above the surface and base 28 m down are modelling choices.
Only this object blocks the simulated signal. The grid supplies the
profiles and checks clear paths. There is no diffraction around the
tip, reflected energy, tide or local sound-speed profile.

Run and verify
--------------

From the checkout root with ARDORA built in release mode, open
:ned:`CorunaCollection` or reproduce the comparison without a GUI.

.. code-block:: sh

   source ./setenv
   cd showcases/underwater/coruna
   ardora --release -u Qtenv -f collection.ini -i ../../vdes/coruna/images -c Staggered -r 0
   python3 collection.py --check

In Qtenv, select **Message/Packet Traffic** in the lower pane and
clear **Animate messages** in preferences to match the captures.
Press **Ctrl+F5** for **Run Until** and choose **Fast (rare updates)**.
In ``Staggered``, stop before **3372** for the gateway and **6163** for
the successful reception. Restart with ``-c Together`` for **6100**.
Select the next message on the timeline to open its inspector.
The chart labels E4CO as ``sensor`` and EPCO as ``epco``. The replay
adds the depth profiles and arrival bars to the recorded events.

To check the queue independently, plot the ``waiting`` vector from
``Staggered``. It rises to one at 289.762 s and returns to zero at
294.266 s. It counts records waiting for submission, excluding the
request already in service.

Both stations use the same :ned:`AcousticInterface` profile at 1,000 bits/s
with a centre frequency of 11,520 Hz, bandwidth of 4,160 Hz and transmit
power of 1 µW. These are simulation settings. The receiver uses a
minimum signal ratio threshold of 3 dB and a background noise setting of
−100 dBm. The EPCO queue closes for 3 s and opens for 8 s. The sample
times are multiples of 11 s. Changing the phase places each sample either
inside the open window or two seconds before it opens. The observation
bytes and sampling timestamps stay identical.

The check runs all five configurations with seed set 1. It compares
the two isolated arrival intervals with those in the shared channel,
checks the obstruction count and follows the original 41 bytes across
the modem, gateway, VDE station, bridge and sink. It reconciles the
queue transitions, radio bursts, acknowledgements and unique deliveries.
Run ``python3 collection.py`` to replace the replay data after an
intentional change. The video, diagrams and Qtenv captures show run 0.

The :download:`data notes <../data/README.md>` describe the shared extract
and its coordinate system. The `nautical chart <https://ideihm.covam.es/portal/licencias/>`_
and `bathymetry <https://ideihm.covam.es/documentos/LICENCIA_GENERICA_MBAR24_CDIHM.pdf>`_
are © Instituto Hidrográfico de la Marina. Noncommercial use only.
Unsuitable for navigation.

Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es
