How much time does terrestrial VDE feedback save?
=================================================

A new radio format triples the information bytes in one slot.
Will the coast station receive the file in a third of the time?

A transfer can spend time waiting for a grant before sending
any data. A faster format can shorten only the part that still
has to be sent. An acknowledgement needs its own opportunity.
In ARDORA we can measure all three intervals at the ship and
coast station.

Follow the same upload twice over terrestrial VHF Data Exchange
(VDE-TER). First keep the format fixed. Then let the receiver tell
the scheduler how good the signal is. Look for the first burst
that can benefit from that feedback.

:ned:`VdeTrafficApp` submits one file. :ned:`VdeTerMac` requests time on the
channel and divides the file among the granted slots. Feedback from the other
station can change the format of later bursts. Mark the first change of
format, the last data arrival and the sender’s confirmation. If the data
finishes earlier but the next return slot stays fixed, the receiver gains more
time than the sender does.

.. figure:: adaptation.svg
   :width: 100%
   :alt: For a 16,000-byte upload the confirmation time drops from 20.093 to 10.493 seconds. For a 15,000-byte download it drops from 13.893 to 11.493 seconds.

   Elapsed time from submission to sender confirmation in run 0.
   The two directions have different payloads and schedules. Compare within each pair.

.. video:: adaptation-packets.mp4
   :width: 100%
   :align: center

``VdeTerRateAdaptation``, run 0. Compare the last two selected Link ID 17
bursts with the first Link ID 19 burst. The radio sends more bits in the
same time.

What the feedback controls
--------------------------

The ship can have bytes ready long before it has permission to
send. The coast station announces channel opportunities in a
bulletin and issues a **grant** for particular resources.
A **Link ID** in the grant selects the modulation, coding and
bandwidth. It determines how much information fits in a slot.

The two formats here both use 100 kHz and 76,800 symbols/s.
Link ID 17 carries 234 information bytes per single-slot burst.
Link ID 19 carries 702. A more efficient format can make a symbol
carry more bits or leave fewer bits for error correction. The
receiver needs a good enough signal to use it reliably.

For a quick lower bound, divide 16,000 by each capacity and round
up. If every information byte carried file data you would need
at least **69 slots** with ID 17 or **23 slots** with ID 19.
Real transfers also need protocol fields. Early bursts must
travel before the receiver has evidence for a recommendation.
The ship then waits for a new grant. Even a perfect recommendation
cannot shorten that initial wait.

Start with the mean signal-to-noise-and-interference ratio
:math:`\overline{\mathrm{SNIR}}` for one burst. ARDORA uses the channel
bandwidth :math:`B` and symbol rate :math:`R_s` to express that ratio per
symbol in dB. It then encodes the result as an integer Channel Quality
Indicator (CQI) between 0 and 255.

.. math::

   \mathrm{SINR}_{\mathrm{sym}} = 10 \log_{10}\!\left(\overline{\mathrm{SNIR}} \cdot \frac{B}{R_s}\right),
   \qquad
   \mathrm{CQI} = \operatorname{round}\!\left(\operatorname{clamp}\!\left(40 + 4\,\mathrm{SINR}_{\mathrm{sym}},\, 0,\, 255\right)\right).

For example, a symbol-level SINR of 10 dB yields 40 + 4 × 10 = 80,
whereas 11 dB yields 84. The receiver tracks the rounded mean across collected
samples to guide its format recommendation.

Try two samples, 80 and 84. Their mean of 82 falls just below the
switching threshold. A third sample of 84 raises the rounded mean
to 83. In ``VdeTerLinkQuality.cc`` that is enough to recommend
Link ID 19. Lower values recommend 17. With no usable samples the
format stays unchanged. This threshold is a model choice. It would
take modem measurements to predict a specific radio's error rate.

Keep the offered bytes fixed
----------------------------

The parent ``VdeTerControlled`` configuration uses different payload
sizes. Run ``VdeTerRateAdaptation`` twice and change only
``adaptiveMode``. That way each comparison uses the same file.

.. literalinclude:: ../../../../examples/vdes/omnetpp.ini
   :language: ini
   :lines: 124-129

Run from ``examples/vdes``. Read three entries in each log. When
did the sender submit the data, when did the receiver get them
and when did the sender see completion?

.. code-block:: sh

   runs=$(mktemp -d)
   for mode in false true; do
       ardora --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="$runs/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$runs/$mode.log" || exit 1
       grep 'terApp\]' "$runs/$mode.log"
   done

Read the two clocks
-------------------

On the uplink, ship 0 submits 16,000 bytes at 35 s. With a fixed format, shore
receives the complete segment at 54.613 s; with adaptation enabled, reception
moves forward to 45.013 s, saving 9.6 s at the receiving application. In both
runs, sender confirmation follows roughly 480 ms later (dropping from 20.093 s
to 10.493 s elapsed).

On the downlink, the coast station submits 15,000 bytes to ship 1 at 82 s.
Adaptation advances delivery from 95.733 s to 91.733 s—a 4 s improvement—yet
sender confirmation moves only from 95.893 s to 93.493 s, a saving of 2.4 s
(13.893 s down to 11.493 s elapsed). Because the final acknowledgment rides on
its own scheduled return opportunity, finishing the data bursts earlier can
leave a longer wait before that acknowledgment slot arrives.

As a follow-up experiment, repeat both runs with a much shorter upload and
inspect how many bytes remain by the time the first CQI recommendation takes
effect. You will see directly why closed-loop rate adaptation delivers dramatic
gains on bulk transfers while having little impact on short messages.
