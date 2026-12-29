45. Choosing the appropriate level of model fidelity
====================================================

.. image:: ../chapter-art/users-guide/fidelity.webp
   :class: chapter-art
   :width: 100%
   :alt: A rocky headland hides one vessel from a radio mast while another crosses open water below it.

A colleague wants to know whether a new mast will improve reception on
the far side of the harbour. You have a detailed model of the receiver,
a chart of the coast and a day of computing time. Which would you use
first? Start by drawing the path from the mast to the ship. Does it
cross open water, pass behind a headland or share a channel with another
transmitter?

A model has enough *fidelity* for a decision when it represents the
effects that could change that decision with sufficient accuracy. You
can test the first half of that statement in a simulator. For the
second you will need evidence about the place you intend to serve.

Find a case where two models disagree
-------------------------------------

Return to the :doc:`one-kilometre crossing <reception>`. Suppose a
planner marks a location for further investigation whenever the desired
signal falls below −50 dBm. This is a screening rule we invent for the
exercise. Keep the receiver settings unchanged.

The ship's antenna is 5 m above the sea. Start with the shore antenna
at 20 m, then consider a 40 m mast and a 100 m hilltop site directly
above the same point on the chart. The direct path gets slightly
longer each time. What would raising the antenna do to the path
reflected from the sea? Sketch the two paths before running the
comparison from the repository root after :doc:`installation </install>`.

.. code-block:: bash

   source ./setenv
   cd showcases/wireless/maritimepropagation
   runs=$(mktemp -d)
   for height in 20 40 100; do
       for c in FreeSpace LossyFlatSea; do
           dir="$runs/$c-$height"
           ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$dir" \
               "--*.receiverMobility.initialZ=${height}m" || break 2
           echo "$c at $height m"
           awk '$1=="vector" && $3=="MaritimePropagation.receiver" &&
                $4=="desiredSignalPower:vector" {id=$2}
                id!="" && $1==id {print $3, $4, 10*log(1000*$4)/log(10)}' "$dir"/*.vec
       done
   done

The columns are time in seconds, power in watts and power in dBm.
Expect two frames at each setting, one second apart. Both traverse
the same stationary link, so repeated values tell us little about
how reception would vary as the ship moves.

.. list-table:: Desired power at 162 MHz, with a fixed horizontal separation of 1 km
   :header-rows: 1

   * - Propagation model
     - 20 m
     - 40 m
     - 100 m
   * - ``FreeSpace``
     - −46.64 dBm
     - −46.64 dBm
     - −46.68 dBm
   * - ``LossyFlatSea``
     - −51.60 dBm
     - −50.33 dBm
     - −49.40 dBm

Read down the 20 m column. A prediction of 21.68 nW becomes 6.92 nW
when the calculation includes the reflected ray. Only the second
prediction falls below our screening level. Now read across.
Raising the antenna hardly affects free-space spreading, but it
changes how the two waves combine. In the reflection model, doubling
the mast height still leaves a deficit of 0.33 dB. Only the 100 m
site clears the threshold, with **0.60 dB to spare**.

Try a −55 dBm screening level. Both models now clear it at all three
heights. At −45 dBm both fail everywhere. These models disagree about
power in every case, yet the difference changes our decision only
when the screening level lies between the predictions. Keep that
level separate from the receiver sensitivity of −140 dBm in
``link-budget.ini``. Counting decoded frames here would miss the
planner's distinction.

Choose the next effect to investigate
--------------------------------------

Think of a second experiment that could make your preferred explanation
fail. For the mast, move the ship behind the headland. A smooth sea
extends through the land in the reflection calculation. Even perfect
knowledge of the reflection coefficient cannot supply the missing
terrain. In the :doc:`coastal crossing <measured-links>`, compare
``TrackOpen`` with ``TrackRidge`` to see how to test the effect of
an obstruction. That experiment supplies its own route and terrain.
For a decision about this harbour, we would need a profile along
the actual path and measurements accurate enough to resolve that
0.60 dB margin.

How much detail does a timeout need?
-------------------------------------

Sometimes a simple calculation can rule out a design. Start a timer
when the last bit of an acoustic request leaves the modem. Stop it
when the complete reply returns. Assume stationary modems 750 m apart,
a sound speed of 1,500 m/s and a responder that waits for the entire
request. Even an instantaneous reply would cost a second of round-trip
travel, so a 0.9 s timer will always expire.

Would 1.1 s suffice? We now need the reply length. At 8 kbit/s
a 150-byte reply takes 150 ms to send. Even before adding a preamble
or processing time, the earliest possible completion is **1.15 s**.
For a 1.2 s timer those omitted effects matter. Together they have to
fit in 50 ms, with room for any additional delay in the channel.
Compare this bound with the :doc:`route discovery timers <reliability>`
to see which events a sender can actually time.

Choose a comparison for a missing reading
-------------------------------------------

Suppose a reading is missing at the destination. Pick one of the explanations
below and cover the last column. Which measurement would allow you
to reject the explanation? The rows refer to separate experiments.

.. list-table::
   :header-rows: 1
   :widths: 25 36 39

   * - Suspected cause
     - What the model needs
     - Check against a second run
   * - The beam was too weak.
     - Keep the planned optical window open and vary attenuation on
       the :doc:`aligned path <optical>`.
     - At 0.34 m⁻¹ the source still sends by light. At 0.32 m⁻¹
       received power clears the threshold and both missing readings return.
   * - Two senders heard silence.
     - Give each sender its own view of the channel. Change when B
       has data ready in :doc:`the listening experiment <carrier-sensing>`.
     - B sends at 1.4 s in the early run. In the other run B waits
       until 2.48 s. Compare arrival intervals at the buoy.
   * - A relay declined to forward.
     - Keep the radio in place and vary the position the
       :doc:`forwarding rule <geographic-routing>` sees.
     - Move the estimated offset from 25 to 25.001 m. Three relay
       submissions become three rejections after reception.
   * - The application never received the packet.
     - Keep both the radio and the destination application in
       the :doc:`harbour exchange <confirmation>`.
     - Leave the port unbound. The ship still sees five confirmations
       while laboratory deliveries fall from five to zero.

For the relay, a successful decode rules out loss on that incoming
hop. It leaves open why the position was wrong. To investigate that
question, replace the supplied coordinates with :doc:`live position
estimates <localization>` and compare them with the true track at
the same instants. Use the :doc:`learning map
</tutorials/maritime/doc/learning-map>` to find the corresponding
interfaces and their limits.

In :doc:`Chapter 46 <controlled-experiments>` we hold the channel model fixed and
compare two interface configurations. The difficult part will be giving
both protocols the same opportunity to succeed.
