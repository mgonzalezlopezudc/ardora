A course through the book
==========================

A Coruña gives us a place to return to. A passenger ship, *Mar de Lúa*,
approaches the harbour. An instrument in the water has a temperature
reading for a laboratory ashore. The same ship can receive that reading
and send it on. What does each participant know when a decision is due?

Keep a notebook with four columns. Record the measurement time, the
node that could observe it, the next decision and the evidence of its
outcome. Use the same columns across the studies below. The harbour
replays share a setting. Their traffic, start times and radio settings
belong to separate simulations. Further chapters use small controlled
networks so that a single change has a visible effect.

Choose a starting point
------------------------

Start with :doc:`the first network <users-guide/network-at-sea>`.
Use :doc:`the chart <users-guide/chart>` to locate the equipment.
For the :doc:`25 m acoustic link <users-guide/at-sea>` calculate
when the first bit arrives. In :doc:`Chapter 4 <users-guide/ch-maritime>`
explain why the application waits longer for the complete reading. The :doc:`installation guide <appendices/i>`
explains which optional features the practical work needs.

A watch on the bridge
~~~~~~~~~~~~~~~~~~~~~

#. After :doc:`reading the chart <users-guide/chart>`, compare
   :doc:`received power <users-guide/reception>` with :doc:`coverage
   <users-guide/horizon>`. If a ship disappears from a display, how
   could you tell a weak signal from a missing report?
#. In :doc:`the radio service chapters <users-guide/radio-services>`,
   follow one position report and one berth request. In the
   :doc:`arrival replay </showcases/vdes/coruna/doc/index>` stop at
   the first acknowledgement. Write what the crew can infer at that
   instant. Then wait for the text of the answer.
#. Jump to :doc:`gateways <users-guide/ch-observations>`. Treat the
   underwater interface as a source of timestamped records. Read
   through :doc:`confirmation <users-guide/confirmation>`, then test
   the evidence in :doc:`Part VII <users-guide/fidelity>`. Defend a
   precise statement about what arrived and at which application.

A receiver below the waterline
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

#. From :doc:`the water column <users-guide/water-column>` work
   through :doc:`channel models <users-guide/channel-models>`.
   Use the first :doc:`lab </tutorials/maritime/doc/labs>` to tell
   an attenuation failure from a frame that simply arrives late.
#. Start :doc:`underwater networking <users-guide/sharing>` with
   one receiver and two arrival intervals. In the :doc:`two-station
   replay </showcases/underwater/coruna/doc/collection>` check which
   loss survives a change in timing. Continue through routing and
   :doc:`retry costs <users-guide/reliability>`.
#. For a fixed network go directly to :doc:`Part VI
   <users-guide/ch-observations>`. Treat the surface service as a
   sequence of opportunities. Use :doc:`Chapter 10 <users-guide/ch-vdes>`
   if you need to explain how the radio obtains one. Finish by
   :doc:`designing a matched comparison <users-guide/controlled-experiments>`
   and evaluating the monitoring mission.

A survey beyond direct contact
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Follow the underwater route through Part IV. Replace the assumed
coordinates with :doc:`measurements <users-guide/ch-underwater>`.
Do the moving-relay half of Lab 2 after :doc:`vehicle motion
<users-guide/vehicle-motion>`. Then take the :doc:`autonomous survey
</tutorials/maritime/doc/autonomous-survey>` through a lost bid and
a return to charge. Score each claimed arrival against the actual track.

Use :doc:`Part VII <users-guide/fidelity>` to design a comparison of
controllers. For Chapter 49 read :doc:`contacts <users-guide/contacts>`
and :doc:`freshness <users-guide/freshness>` if you skipped Part VI.
In Part VIII, examine :doc:`collection <systems/53>`,
:doc:`cooperation <systems/54>` and :doc:`energy <systems/56>`.
Explain how a vehicle could return with a full battery and an empty
record of observations.

Integrating and extending a system
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Read Parts I–VIII in order to design a complete system. In the
:doc:`observatory <systems/57>`, follow an alarm from measurement to
action. Decide whether the :doc:`larger fleet <systems/58>` can be
studied with a simpler model. Conclude with :doc:`the failure review
<systems/59>`. For each requirement identify a fault that could break it
and a measurement that would show the break.

To implement a protocol, revisit :doc:`access timing
<users-guide/scheduled-access>` and :doc:`experimental controls
<users-guide/controlled-experiments>`. Start at :doc:`the module
boundary <development/60>`. Change one decision in :doc:`the access
exercise <development/64>` and :doc:`test the implementation
<development/69>`. For a separate exercise, :doc:`trace a reading
through a gateway <development/67>`. Finish with
a :doc:`reproducible contribution <development/70>` that another
reader can challenge.

Use the :doc:`experiment finder <experiments>` to repeat a comparison
with different assumptions. Look up units in :doc:`Appendix B
<appendices/b>` before transferring a parameter between studies.
