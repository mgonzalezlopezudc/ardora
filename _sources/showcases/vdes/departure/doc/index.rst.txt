Out of A Coruña
===============

The passenger ship *Lume* leaves Centenario Norte. At 08:02 UTC its
radio receives a water level of **+82 cm**. One display gives the crew
a water depth of **15.53 m**. The other leaves the value blank.

Both runs use the same chart, seabed, ship track and radio traffic.
Only the oldest reading the crew will accept changes, from 60 seconds
to 61. Can you find the fraction of a second that matters?

.. container:: departure-replay

   :download:`Download the offline replay <../replay.html>` or use the controls below.

   .. raw:: html

      <iframe title="Out of A Coruña, interactive chart and depth profile"
              style="display:block;width:100%;height:740px;border:0;border-radius:8px"></iframe>
      <script>
      {
        const box = document.currentScript.parentElement;
        const frame = box.querySelector("iframe");
        window.addEventListener("message", event => {
          if (event.source === frame.contentWindow && Number.isFinite(event.data?.departureHeight))
            frame.style.height = frame.clientWidth > 900 ? "740px" : Math.min(1500, Math.max(450, event.data.departureHeight)) + "px";
        });
        frame.src = box.querySelector("a.download").href;
      }
      </script>

Select **First level**. Drag the divider to compare the electronic
nautical chart with the shaded seabed. The ship follows the dashed line.
Dots behind it mark positions received at shore. Dots above the depth
trace mark water-level reports received aboard. Drag the trace to move
the ship or use the circular arrow and press **Play** to start at the quay.

What happened in those 286 milliseconds?
-----------------------------------------

At **65.226 s**, shore receives a question over the terrestrial data
service of the VHF Data Exchange System (VDE-TER).

    Outbound from Centenario. Is the gauge online?

Select **Reply**. At **105.146 s** the ship receives a separate message
from shore.

    Gauge online. Water levels follow on AIS.

Each text travels in Message 92 and gets its own Message 13
acknowledgement. The reply confirms the instrument is running. To learn
the level, *Lume* needs a broadcast over the Automatic Identification
System (AIS). Follow the first observation from the gauge to the ship.

.. list-table::
   :header-rows: 1

   * - Event
     - Time from departure
     - Age of the reading
   * - Gauge samples the level
     - 60.000 s
     - 0 s
   * - Shore submits AIS Message 8
     - 120.000 s
     - 60.000 s
   * - Transmission starts on channel B
     - 120.240 s
     - 60.240 s
   * - The ship receives the report
     - **120.286 s**
     - **60.286 s**

The report spends 240 ms waiting for access and about 46 ms on air.
Propagation adds about 2.5 microseconds. The receiver checks the age
**at reception**. The radio delivered the packet in both runs.
Only ``ExtraSecond`` accepted the reading. Select **Update** to see
both runs accept +79 cm at 205.593 s.

Why is the water deeper than the seabed reading?
------------------------------------------------

The grid gives the distance down from a fixed reference surface called
chart datum. The gauge gives the height of the water above that same
surface. At the first reception, the latest whole-second sample beneath
*Lume* is 14.71 m. Adding 0.82 m gives **15.53 m** of water. Without a
level the replay leaves the estimate blank. Substituting zero would
claim the water was exactly at chart datum.

Select **Shallowest**. At 229 s the seabed is 14.56 m below datum,
the smallest of the 960 one-second samples. Both runs now show
**15.35 m** of water. Continue past the breakwater and watch the
profile deepen even as the reported level falls.

.. video:: departure.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: A 58-second tour reveals the bathymetry, follows the two VDE messages and compares the ship's two age limits as the first level arrives.

Pause the tour at **0:19** for the first reading and at **0:53** for
a different reason an update can be missing. At 925 s shore gets
``AIS_NO_ACCESS`` when it submits the sixth observation. There is no
corresponding transmission. Both displays retain +66 cm from 08:12 UTC.
The age test runs once per arrival. It does not erase a value already
on screen.

Check the two runs in Qtenv
---------------------------

After the :doc:`release build </install>`, run these commands from the
checkout root. Use a separate result directory for each run.

.. code-block:: bash

   source ./setenv
   cd showcases/vdes/departure
   ardora --release -u Qtenv -i ../coruna/images -c ExtraSecond -r 0 --result-dir=results/ExtraSecond
   ardora --release -u Qtenv -i ../coruna/images -c OneMinute -r 0 --result-dir=results/OneMinute

Use **Run Until** with a time of **145 s**. Look for the weather line
under the acknowledgement. In ``OneMinute`` the ship still says
**Waiting for weather**. The depth trace continues in both runs.

.. figure:: level.png
   :width: 100%
   :alt: Qtenv at 144 seconds shows nine position fixes, a level of 82 cm and a seabed depth of 14.7 metres.

   With the 61 s limit the crew can read the level. The blue strip
   samples the seabed once a second, independently of radio reception.

.. figure:: turn.png
   :width: 100%
   :alt: Qtenv at 780.505 seconds shows Lume northbound, 122 fixes, 66 cm on the weather line and 20.7 metres below datum.

   Run until 781 s. The line around the breakwater joins the positions
   decoded at shore. The right edge of the strip shows the latest
   depth below datum.

Reproduce the evidence
----------------------

Run 0 uses seed set 1. In the same directory, ``python3 replay.py --check``
runs both cases in Cmdenv and checks the bundled replay. It matches
the received AIS sentences in ``received.nmea`` with the radio times in
``shore.csv``, then checks which levels reached the ship's
:ned:`HarbourReports` application using its log, counters and
``weatherAge`` vector. The weather broadcast uses Message 8, designated
area code 001 and function identifier 31. Five levels arrive. Four
pass the 60 s test and all five pass the 61 s test. In both runs shore
records 141 ship positions.

:ned:`VesselTrackMobility` follows the timed legs in ``outbound.csv``.
The ``TrackDepthObserver`` module projects the ship's geographic position
into the grid and records ``bottomDepth`` at seconds 0 through 959.
The replay draws the short legs in chart coordinates and checks every
recorded depth against the corresponding cell. It also checks the cells
crossed between waypoints. The seabed supplies context for the received
level. It does not steer the ship or change radio propagation.

Run ``python3 replay.py`` to refresh the embedded data. To record the tour
again, use ``python3 movie.py`` with Playwright, its Chromium browser and
FFmpeg installed. The Qtenv images are separate captures.

Chart, bathymetry and limits
-----------------------------

The chart comes from the
`IHM electronic nautical chart service <https://ideihm.covam.es/portal/servicios-web/>`_.
It is the same north-up image as the :doc:`berth approach <../../coruna/doc/index>`,
retrieved on 25 December 2026. Chart © Instituto Hidrográfico de la Marina.
The `chart reuse terms <https://ideihm.covam.es/portal/licencias/>`_ apply.

The relief uses the 2024
`IHM MBAR24 tile ES400412 <https://cdihm.cnig.es/CentroDescargasIHM/detalleArchivo?sec=2066>`_.
Its 16 m World Mercator spacing corresponds to about 11.65 m on the
ground here. The vertical reference is IHM's hydrographic datum
(SRVH). The :doc:`underwater exercise <../../../underwater/coruna/doc/index>`
shares this extract. The chart remains visible outside the grid and
where the grid has no submerged sample.

**Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es**.
See the `MBAR24 licence <https://cdihm.cnig.es/CentroDescargasIHM/licencia/LICENCIA_GENERICA_MBAR24_CDIHM_V2.pdf>`_.

The ship, route, stations, messages and gauge readings are fictional.
The estimate applies one gauge reading across the harbour and holds
it until the next accepted update. It omits waves, vessel motion and
draught. It cannot establish under-keel clearance. The IHM has no
role in the simulation. **Noncommercial use only. Unsuitable for navigation.**
