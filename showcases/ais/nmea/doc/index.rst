From an AIS burst to a live chart
=================================

The vessel vanishes from the chart. On the machine beside it, a file keeps
growing by one line at a time. Find the ship’s last report in that file and
you can spare yourself a long search through the radio model.

A decoded AIS report becomes one or more text sentences for the
chart plotter. A bridge sends the sentences over UDP. Inspect
both sides of that conversion in ARDORA. First check the simulated
receiver, then watch the loopback interface and change when the
external listener starts. The chart can be empty in either case.

.. figure:: nmea.svg
   :width: 100%
   :alt: A decoded AIS report is written to a file and exported as NMEA sentences on loopback UDP to a chart application.

   Compare the local sentence file against the UDP stream received on the host.
   A sentence that appears in the file but never reaches the socket narrows the
   fault immediately to the export bridge or the listening application.

.. video:: nmea-packets.mp4
   :width: 100%
   :align: center

``LoopbackNmea``, run 0. Two VHF bursts produce two local UDP handoffs. The
arrows stop at the simulated UDP module, before any host chart application
reads the sentences.

Follow the units of data
------------------------

In :ned:`AisNmeaLive` the ship receives an Automatic Identification System
(AIS) broadcast from shore. :ned:`AisNmeaRecorder` converts each decoded
message to NMEA 0183, a text format that marine instruments use to exchange
data. An ``!AIVDM`` sentence describes a received message. The related
``!AIVDO`` format describes an own-vessel report. This recorder listens only
for received messages.

A character represents six payload bits. A long message needs several
sentences. Each gives the total number of fragments, its own fragment number
and a checksum (``*HH``). A carriage return and line feed (``\r\n``) end the
sentence.

:ned:`AisNmeaUdpApp` sends each sentence in its own UDP datagram. If a chart
receives only the first of two fragments, it still lacks a complete message.
Compare **reassembled messages** with decoded radio reports before counting
chart updates.

On Linux, enable INET's ``NetworkEmulationSupport`` and build both
libraries in debug mode. The simulation uses OMNeT++'s real-time
scheduler and lasts only 0.7 seconds. Start the UDP listener first.
It cannot recover datagrams sent before it was listening.

Observe the loopback interface
------------------------------

In a first terminal, start a minimal Python listener bound strictly to the
loopback address. Stop it with Ctrl+C once the simulation finishes.

.. code-block:: python

   import socket

   with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as listener:
       listener.bind(("127.0.0.1", 40001))
       while True:
           sentence, peer = listener.recvfrom(65535)
           print(peer, repr(sentence))

In a second terminal, run the simulation from ``examples/aisnmea`` and inspect
the recorded file:

.. code-block:: sh

   ardora --debug -u Cmdenv -c LoopbackNmea -r 0
   cat nmea.txt

Verify that the sentence order and ``\r\n`` line endings received on UDP match
``nmea.txt`` exactly. The bridge transmits from local port 40000 to port
40001; stop the listener to release port 40001 before running the automated
test suite below, which binds its own receiver.

Introduce two different gaps
----------------------------

Two companion configurations reproduce the most common integration failures so
you can see how their signatures diverge across the file and the socket:

* **Radio loss** (``LoopbackLoss``). Raising the receiver sensitivity threshold
  to 100 dBm prevents any radio burst from qualifying. Both ``nmea.txt`` and
  the UDP listener remain completely empty.
* **Bridge stops early** (``LoopbackStop``). Export halts at 0.18 s while the
  simulated radio keeps decoding. The UDP listener receives only the first
  datagram, whereas ``nmea.txt`` continues to grow—and that first sentence
  still matches byte for byte. Comparing file against socket is an immediate
  diagnostic whenever a live chart freezes while radio reception continues.

Run the automated checks from the ARDORA root directory. The optional second
command requires pyais 3.3.1 and runs for roughly 130 seconds of wall-clock
time:

.. code-block:: sh

   python3 -m unittest discover -s examples/aisnmea -p test_nmea_live.py
   AIS_NMEA_MULTIPART=1 python3 -m unittest discover -s examples/aisnmea \
       -p test_nmea_live.py -k multipart

The multipart test joins the NMEA fragments of the 100-byte Message 8 from
:doc:`../../multislot/doc/index`. It checks every reconstructed byte. A radio
slot and an NMEA sentence divide up the same payload at different places. To
see the reports on a chart, replace the Python listener with an OpenCPN UDP
input on port 40001. Centre the chart near 52° N, 4.5° E and run
``LoopbackMultipart``. This longer example uses a different harbour from the
0.7 s loopback checks.
