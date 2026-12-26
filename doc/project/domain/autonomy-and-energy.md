# Autonomy and energy

![Three vehicles commit to three tasks, but two choose the same site, leaving one site unclaimed.](../../src/chapter-art/photorealistic/three-commitments.svg)

Three vehicles come back with three assignments. Spread the assignments out
by site and you might find an empty column. Two vehicles picked the same
place.

Check the last message each vehicle received before it committed. Could it
have known about the other choice?

Use the evaluator's view of true state to measure the outcome. For
each controller, list the position, energy and peer observations
available at that instant. Apply this check to the bidding and
charging experiments below.

## Delayed bids

Hold tasks and geometry fixed and drop one bidding round. Compare the
commitment sets at 3 s and 18 s, including which vehicle owns each task.
A recovered count of three cannot establish that assignments are
conflict-free. Inspect task identities and the last bid received before
each decision. Delay a bid across the decision boundary to reveal use of
future information.

## Compare missions at equal horizons

Record stored energy at a common start and end. Sum consumption and
generation in joules across state intervals and reconcile the change in
storage. Account for clipping at capacity and shutdown at depletion.
Separate propulsion, radio, sensing and docking costs. A short failed
mission can consume less energy simply because it stopped earlier.

Compare `EnergyMissionUnaware` with `EnergyMission` through 40 s. Report
return status and time alongside residual energy. Include a docking delay
or denied reservation when testing robustness. Charging success in these
scenarios says nothing about mechanical capture or real battery ageing.
