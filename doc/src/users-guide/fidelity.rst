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

A direct ray spreads out as it travels. A second ray reflected from the
sea can partly cancel the first. Predict which model will flag the site.
Then run both from the repository root after :doc:`installation </install>`.

.. code-block:: bash

   source ./setenv
   cd showcases/wireless/maritimepropagation
   runs=$(mktemp -d)
   for c in FreeSpace LossyFlatSea; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs/$c" || break
       awk '$1=="vector" && $3=="MaritimePropagation.receiver" &&
            $4=="desiredSignalPower:vector" {id=$2}
            id!="" && $1==id {print $3, $4, 10*log(1000*$4)/log(10)}' "$runs/$c"/*.vec
   done

The columns are time in seconds, power in watts and power in dBm.
Check the node name if you find two results for one transmission.
The transmitter also has a recording for the same quantity.

.. list-table:: One geometry, two predictions
   :header-rows: 1

   * - Model
     - Received power
     - Margin above −50 dBm
     - Investigate?
   * - ``FreeSpace``
     - 21.68 nW
     - +3.36 dB
     - No
   * - ``LossyFlatSea``
     - 6.92 nW
     - −1.60 dB
     - Yes

The change in the prediction is nearly 5 dB. Does this matter if the
screening level is −55 dBm? Both predictions now clear the threshold.
At −45 dBm both fail. The difference matters most when the decision
lies between the predictions. Neither value tells us how many frames
a busy receiver decodes. We would need the timing and power of other
signals and the receiver's decision rule.

Choose the next effect to investigate
--------------------------------------

Think of a second experiment that could make your preferred explanation
fail. For the mast, move the ship behind the headland. A smooth sea
extends through the land in the reflection calculation. Even perfect
knowledge of the reflection coefficient cannot supply the missing
terrain. Compare a :doc:`coastal path profile <horizon>` with the open
crossing before spending time on the demodulator.

The same test works below the surface.

* **Will the acknowledgement arrive before timeout?** Start with a
  direct acoustic path. At 1,500 m/s a separation of 750 m consumes
  1 s of round-trip travel alone. A timer of 0.9 s starting at the
  end of the request already fails, even with instantaneous processing.
  A 1.1 s timer leaves 100 ms for turnaround and the entire reply.
  Use :doc:`Chapter 20 <channel-models>` if delayed arrivals could change the result.
* **Will the relay make progress?** Perfect coordinates let you check
  the forwarding geometry. To study a relay that loses its position
  estimate, keep its physical route fixed and change the information
  available to the routing protocol. Compare the ideal and replay
  controls in :doc:`Chapter 27 <geographic-routing>`.
* **Will shore see fresher readings?** Substitute an instantaneous
  first hop on your timeline. If both versions still wait in the same
  queue for the same contact, the next useful measurement is the
  departure time at the gateway.

Write down one omitted effect for each prediction and a condition
under which it matters. For example, a 150-byte reply at 8 kbit/s
requires 150 ms before any extra framing. That alone rules out the
1.1 s timer. You have learned something useful even before selecting
a more elaborate propagation model.

In :doc:`Chapter 46 <controlled-experiments>` we hold the channel model fixed and
compare two interface configurations. The difficult part will be giving
both protocols the same opportunity to succeed.
