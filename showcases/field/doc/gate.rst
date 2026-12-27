Through the Golden Gate
=======================

The crew asks shore for a ferry update. A message comes back in just over a
second. If you stop the replay there, you’ll miss the answer by **more than
seven minutes**.

Both messages travel from shore to ship. Find the field that tells the crew
which one is just a radio acknowledgement.

.. video:: field-gate.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Follow an inbound ship and two ferries. Compare the same two short texts with and without radio acknowledgements.

Choose **Golden Gate** in the :download:`offline replay <../replay.html>`.
The Automatic Identification System (AIS) provides the position reports.
The question, answer and acknowledgements use terrestrial VHF data
exchange (VDE-TER). The background contains modified Copernicus Sentinel
data from 2025.

In the :download:`illustrated guide (PDF) <../Four-places-at-sea.pdf>`,
compare the runs on page 4 and follow the ship’s question, the
acknowledgement and the reply on pages 11–15.

Identify the ship
-----------------

Launch ``Confirmed`` from ``showcases/field``. Use
:ref:`Run Until <field-qtenv>` for each numbered stop. The ``-i data``
option loads the chart. The captures hide the general message animation
so the orange arrow on the chart is easy to follow.

.. code-block:: bash

   ardora --release -u Qtenv -i data -f gate.ini -c Confirmed -r 0

.. figure:: qtenv/gate-11404.png
   :width: 100%
   :alt: The shore AIS receiver is about to process a Class A position report with message ID 1 and MMSI 366990081.

   **#11404 · Position report.** Expand **dissected data → decoded AIS
   message**. The ship’s Maritime Mobile Service Identity (MMSI) is
   ``366990081``. The speed field reads 168 tenths of a knot, or 16.8 knots.

Several packet rows refer to sender event **#11379**. These are radio
copies of one burst. The chart counts only the inbound ship's positions
decoded at shore. The panel still shows the previous fix because the
next event has yet to run.

Read the question and its acknowledgement
-----------------------------------------

At 245 s the ship submits the text “Inbound at the bridge. Request ferry
update.” Transmission starts at 245.306667 s. Stop at **#11894** and
expand **data** at the receiving application.

.. figure:: qtenv/gate-11894.png
   :width: 100%
   :alt: Qtenv at shore.terApp shows Message 92 with a 44-byte payload from the inbound ship. The chart says Awaiting acknowledgement.

   **#11894 · Question.** The 44-byte text and the 13-byte header
   make a 57-byte Message 92. The 235 bytes in the traffic log count
   the whole radio frame, including padding.

.. figure:: qtenv/gate-11935.png
   :width: 100%
   :alt: Qtenv at ship.terMac highlights byte one with value 13. The log shows the return transmission from shore.

   **#11935 · Acknowledgement.** Expand **data → byte[235]**. Byte 0
   gives link identifier 17. Byte 1 gives message type 13. Shore sent
   this acknowledgement at 246.240 s in **#11911**.

Step to **#11936**. The ship’s application sees ``VDE_SUCCESS``.
The radio has confirmed the question reached shore. The crew still
has no ferry information.

Find the answer
---------------

.. figure:: qtenv/gate-37555.png
   :width: 100%
   :alt: The orange arrow points from shore to the ship. The inspector shows a second Message 92 carrying 34 bytes to 366990081.

   **#37555 · Answer.** The source and destination have exchanged
   places. This Message 92 contains the 34-byte text “Two southbound
   ferries in the bay.”

The scenario schedules this reply independently at 670 s. The interval
between question and reply is a scenario choice. At **#37639**, shore
gets confirmation for the second text. This run records confirmation
at 671.465844 s. The offline replay records it at 671.439177 s. Both
show the ship receiving the answer at 671.065844 s.

What does success mean without an acknowledgement?
--------------------------------------------------

Restart with ``-c Unconfirmed``, or choose **Without ACK** in the replay.
An ACK is a radio acknowledgement. Watch the order of local completion
and peer receipt.

.. figure:: qtenv/gate-11886.png
   :width: 100%
   :alt: In Unconfirmed the ship's service indication shows VDE_SUCCESS at 245.332500 s. The log identifies the outgoing frame as Message 93.

   **#11886 · Local completion.** The ship reports success when it
   finishes sending Message 93. Shore receives the question at
   **#11895**, about 4.3 microseconds later.

.. list-table::
   :header-rows: 1

   * - Event
     - Ship asks
     - Shore replies
   * - Peer receives in both runs
     - 245.332504 s
     - 671.065844 s
   * - Sender finishes with ACK
     - 246.265838 s
     - 671.465844 s
   * - Sender finishes without ACK
     - 245.332500 s
     - 671.065833 s

In the reverse direction the gap is 10.7 microseconds. Both texts
arrive in both runs. Without an ACK the sender needs the peer’s log
to verify reception.

Where do the tracks come from?
------------------------------

The `NOAA archive <https://www.fisheries.noaa.gov/inport/item/70162>`_
supplies roughly one position per minute for MSC TERESA, CETUS and HYDRUS
between 03:38 and 04:08 UTC on 15 June 2023. ARDORA generates new reports
between those positions. The station identities and texts are fictional.

Both runs give the same 1,497 simulated Class A fixes at shore, including
284 for the inbound ship and 629 and 584 for ferries A and B. The replay
shows all three tracks. Only the inbound ship contributes to the Qtenv
chart’s **AIS** counter.
