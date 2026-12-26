Can four VDES services share one harbour?
=========================================

A satellite starts a download to ship 1 at 100 s. The ship gets the data at
182.992 s. In the middle of that interval, ship 0 sends a report to shore
and ship 2 broadcasts harbour conditions. How much room is left for routine
AIS position reports?

A pending request can span many slots without occupying the
transmitter continuously. Use the timeline to locate gaps
between bursts. Then compare two runs of ``IntegratedVdes``
with the same clocks, vessel profiles and application-specific
messages (ASM). Only the VDE application traffic is switched off
in the control.

.. figure:: integrated.svg
   :width: 100%
   :alt: Timeline of a satellite short upload, a satellite downlink, a terrestrial message and an application-specific message with AIS reports continuing throughout.

   Time runs from submission to local completion. The long satellite request
   is still pending when the terrestrial and ASM requests finish.
   The bars include waits between radio bursts.

.. video:: integrated-packets.mp4
   :width: 100%
   :align: center

``IntegratedVdes``, run 0. Watch the satellite and terrestrial exchanges,
then pick out the AIS and ASM broadcasts from ship 2.

Inside :ned:`VdesVessel`, :ned:`AisMac` schedules position reports,
:ned:`AsmMac` handles short application-specific messages, and
:ned:`VdeTerMac` and :ned:`VdeSatMac` carry the two data services.
:ned:`VdesTransmissionCoordinator` arbitrates access to the ship’s
transmitter. Compare actual burst start times **on the same vessel**. Two
different vessels can be on the air at the same time without competing for the
same equipment.

Separate four jobs
------------------

ITU-R M.2092 integrates four complementary maritime radio services into a single
architecture:

* **AIS** (25 kHz) carries periodic vessel position and safety-of-navigation
  reports.
* **ASM** (16 kHz) offloads short application-specific broadcasts onto dedicated
  frequencies.
* **VDE-TER** (up to 100 kHz) provides high-rate, scheduled terrestrial links
  between vessels and coast stations (or peer-to-peer).
* **VDE-SAT** (50–100 kHz) extends data exchange beyond coastal range through a
  separate satellite access procedure.

When simultaneous requests compete for one ship’s transmitter, the coordinator
gives AIS first priority. ASM follows, then VDE-TER and finally VDE-SAT. A
routine position report can therefore take precedence over a file transfer.

It is equally important to distinguish overlapping *application lifetimes* from
overlapping *radio signals*. A long-running transfer spends most of its duration
waiting for scheduled grants, paging responses, or acknowledgments rather than
actively occupying the transmitter. Establishing actual RF interference requires
tracing individual bursts, their center frequencies, and their arrival times at
a common receiver.

Keep a background workload
--------------------------

Open ``examples/vdes/omnetpp.ini``. The ``data`` variable turns the three
extra VDE transfers on or off together. Both runs keep the same Class A
position reports on every ship. Ship 2 requests the same ASM broadcast at 153
s.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 183-194

Run both configurations from ``examples/vdes``: run 0 enables the extra VDE-SAT
and VDE-TER requests, while run 1 serves as the baseline control with those
requests disabled:

.. code-block:: sh

   for r in 0 1; do
       ardora --release -u Cmdenv -c IntegratedVdes -r "$r" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false \
           --result-dir="results/mix$r" > "mix$r.log"
       grep -E '(satApp|terApp|asmApp)\]' "mix$r.log"
       grep 'reportsTransmitted:count' results/mix$r/*.sca
   done

Trace the busy run
------------------

In run 0, the VDE-SAT activity begins at 85 s when ship 0 submits a one-byte
uplink to the satellite; the satellite receives it at 91.527 s and ship 0
completes locally at 96.192 s. Shortly afterward, at 100 s, the satellite
initiates an 1,800-byte downlink to ship 1, which is delivered at 182.992 s and
confirmed at 191.261 s.

While the satellite transfer is still in progress, ship 0 submits 13 bytes
over VDE-TER at 150 s. Shore receives them around 150.733 s. Ship 2 requests
its ASM broadcast at 153 s and records local completion at 153.479 s. When
reading the trace, always match each request ID with its full module path,
since independent senders each number their own requests starting at 1.

Comparing the two runs confirms that routine AIS reporting is undisturbed:
each vessel transmits 18 AIS reports in both runs, and the shore reception
counter remains steady at 39. Ship 2 actually finishes its ASM request
slightly later in the control run, at 154.013 s. A different slot can account
for that shift. One pair of schedules cannot tell us whether adding traffic
generally helps. Check receptions separately from transmission counts.

To isolate a single cross-service scheduling conflict in detail, continue with
:doc:`../../sharing/doc/index`. To study fleet size, open ``VdesScalability`` in
``examples/vdes/omnetpp.ini``. It uses fleets of 10, 100 and 1,000 vessels.
For each size, compare two runs. In one, the coast station stays on. In the
other, it shuts down at 75 s and restarts at 87 s.
