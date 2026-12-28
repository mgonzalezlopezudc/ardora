The Silent Line
===============

Two transmitters send at the same instant, three kilometres apart.
The station halfway between them misses both packets. The stations
on either side receive **both**, including the packet that travelled
straight past the silent station.

Can you move the silence one station east without moving any equipment?

.. container:: silent-line

   :download:`Download the interactive replay <../replay.html>` to explore all
   34 runs offline. Select any numbered station to see when each burst arrives.

   .. raw:: html

      <iframe title="The Silent Line interactive acoustic replay" allowfullscreen
              style="display:block;width:100%;height:720px;border:0;border-radius:8px"></iframe>
      <script>
      {
        const container = document.currentScript.parentElement;
        const frame = container.querySelector("iframe");
        frame.src = container.querySelector("a.download").href;
        window.addEventListener("message", event => {
          if (event.source === frame.contentWindow && Number.isFinite(event.data?.lineHeight))
            frame.style.height = event.data.lineHeight + "px";
        });
      }
      </script>

Press **Play**. The bright edge of each band marks the first bit and
the back edge marks the last. A station lights its left lamp when the
packet from West reaches its application and its right lamp for East.
A cross marks a missing delivery. The bars show the full arrival
intervals at the selected station. The white cursor follows the clock
while it is inside that interval.

Move the meeting point
----------------------

Select **37 B** and try three settings. Each press of **+** delays East
by another 200 ms from the simultaneous start. The replay pauses with
the bursts crossing. Use **Jump to arrival** and **Play** to watch the
selected receiver.

.. list-table::
   :header-rows: 1

   * - East waits
     - Where the leading edges meet
     - Packets delivered
   * - 0 ms
     - At station 5
     - 16 of 18
   * - 200 ms
     - Halfway between 5 and 6
     - **18 of 18**
   * - 400 ms
     - At station 6
     - 16 of 18

The stations are 300 m apart. At 1,500 m/s, sound takes 200 ms to
travel one interval. Step from station 5 to station 6 and the packet
from West takes **200 ms longer** to arrive. The packet from East takes
**200 ms less**. East has to wait 400 ms to make the two arrive together
again.

Why 100 extra bytes cost four deliveries
----------------------------------------

Set **East waits 200 ms** and select **station 5**. West starts at
0.200 s and East at 0.400 s. Each packet travels 1,500 m. Their leading
edges arrive at 1.200 s and 1.400 s.

The modem sends a 50 ms preamble, a 96-bit physical header and the
frame. UDP, IPv4 and the link layer add 51 bytes to the payload. For
the shorter packet that makes 96 + 8 × (51 + 37) = 800 bits after the
preamble. At 8,000 bits/s those bits take 100 ms, bringing the whole
burst to **150 ms**.

* With **37 bytes**, the first burst ends at 1.350 s. The receiver has
  **50 ms free** before the next one starts.
* Switch to **137 bytes**. The extra 800 bits take another 100 ms.
  The first burst now ends at 1.450 s. The bursts
  **overlap for 50 ms**.

Press **Play** and watch the receiver change from **Receiving** to
**Busy** at 1.450 s. It tried to decode the first packet and failed.
By then the start of the second packet had already passed. The receiver
senses its tail until 1.650 s. Select **station 6** to see the same loss with East
arriving first.

.. video:: silent-line.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Three acoustic exchanges. At the middle station two bursts overlap completely, then separate by 50 ms, then overlap by 50 ms when the payload grows.

The 36-second film slows down at station 5. At **0:12**, East begins
waiting 200 ms. At **0:24**, both packets grow by 100 bytes. The film
counts deliveries as they happen. The replay also shows the
final tally below the controls while you move the clock.

Can a different delay save the longer packets?
----------------------------------------------

.. figure:: deliveries.svg
   :width: 840px
   :alt: At nine delays, one station misses both packets with either payload. At the eight intermediate delays all stations get the short packets but two neighbouring stations miss the long ones.

   Each row compares two runs. Read across stations 1 to 9 from west to
   east. Follow the crosses down either panel to see the loss move.

The best place to put the crossing inside the row of stations is
halfway between neighbours. Even there the closest receivers hear the
two leading edges just 200 ms apart. A 250 ms burst always overlaps
another at one or more receivers in this sweep. Move the crossing beyond
station 9 and all nine can receive both long packets. In the extra
``Beyond`` run, East waits 2 s. Station 9 has the tightest gap, with
150 ms to spare. The last delivery now takes until 4.250 s.

This is a synthetic, straight-line experiment at 400 m depth.
The :ned:`AcousticRadioMedium` uses a direct path at constant speed.
The ship, lighthouse and seabed are scenery. The width of a band shows
how far sound travels during a burst. Its brightness has no power scale.

The model uses a 1 mW equivalent source power, −100 dBm of background
noise in the 4,160 Hz band and a 20 dB minimum
signal-to-noise-and-interference ratio for decoding. With that threshold
the first packet fails in every overlap here. A different power balance
or receiver can change that outcome. See
:doc:`how a receiver shares a channel </doc/src/users-guide/sharing>` and
:doc:`the two sensors off A Coruña <../../coruna/doc/collection>`.

Reproduce the crossing
----------------------

After the :doc:`release build </install>`, run these commands from the
ARDORA root. Use **Long**, run **9** in Qtenv.

.. code-block:: bash

   source ./setenv
   cd showcases/underwater/silentline
   ardora --release -u Qtenv -c Long -r 9

.. figure:: qtenv.png
   :width: 100%
   :alt: At 2.45 s Qtenv shows zero out of two packets above station indices 4 and 5. All seven other stations show two out of two.

   Pause before event 196 in this run. Qtenv numbers the modules from
   zero, so the two empty counters above ``station[4]`` and ``station[5]``
   belong to stations 5 and 6 in the replay. Each counter combines the
   two receiving applications at that station.

For the terminal comparison, stay in the same directory.

.. code-block:: bash

   ardora --release -u Cmdenv -c Short -r 9
   ardora --release -u Cmdenv -c Long -r 9
   ardora --release -u Cmdenv -c Beyond -r 0
   python3 replay.py --check

The :download:`network <../SilentLine.ned>` has a UDP sink for West on
port 5000 and another for East on 5001 at each station. In the
:download:`configuration <../omnetpp.ini>`, each of the 17 offsets
runs once with each payload. Runs 8, 9 and 10 give the three rows in
the first table. All runs use seed set 1 and stop at 5 s. The replay
ends when the last burst clears the last listening station.

The :download:`checker <../replay.py>` includes ``Beyond``, ``WestOnly``
and ``EastOnly``. Each transmitter alone delivers the larger packet to all
nine stations. The checker uses the recorded transmit times and the
geometry to predict the arrival intervals. It checks receiver states,
the signal ratio, incorrect frames and deliveries on each port, then
compares the recorded events with the replay. Run ``python3 replay.py``
to refresh the replay and figure after changing the experiment and its
checks.
