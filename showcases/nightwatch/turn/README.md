# Blind Turn

[Follow the experiment in Qtenv with annotated stops and captures](../doc/turn.rst).

At 183 s the shore station puts the turning vessel **one metre** from
the crossing vessel's true position. The vessels are 784.70 m apart.

In both runs the first ship turns north at 100 s while the second
continues north across its old course. In `Blind`, the first ship's
station shuts down at the turn and restarts at 210 s. In `Clear`,
it keeps broadcasting. The shore tracker projects the last reported
position along the last reported course.

| Run 0 observation | Time | What to look for |
| --- | ---: | --- |
| Last report before shutdown | 91.038 s | The ship still heads east. |
| Track error | 180 s | 755.66 m in Blind and 0.43 m in Clear. |
| Crossing | 183 s | The stale prediction lies on the second ship's track. |
| Peak sampled error | 270 s | Shore places the first ship 1,605.85 m from its true position. |
| First new report | 270.158 s | The next whole-second sample shows a fresh prediction. |

The tracker marks a report stale after 15 s. This experiment deliberately
allows extrapolation for 180 s. Restarting the station leaves the old
prediction in place until the ship sends another report and shore receives it.

## Reproduce the result

Activate the ARDORA release environment, then run these commands from
this directory.

```sh
ardora --release -u Cmdenv -c Blind -r 0
ardora --release -u Cmdenv -c Clear -r 0
python3 trace.py --check
```

The check runs both cases in fresh directories. It verifies the receiver,
unique samples, report positions, outage, crossing and recovery. To update
`trace.json` after changing the experiment, run `python3 trace.py`.
The supplied results use OMNeT++ 6.5.0, INET 4.8.0 and ARDORA release
libraries with seed set 0, no warmup and a 300 s limit.

## Read the trace

The network is `AisVesselTrackingShowcase`. ARDORA's
`AisMeasurementObserver` records the reports delivered to shore and
the predictions from `AisVesselTracker`. Each vessel sample includes
the predicted position, status and report age. An unavailable prediction
is marked `null`.

The fictional waypoints in `turn.csv` and `crossing.csv` determine the
ships' motion independently of the radio shutdown. The script follows
INET's `GnssTrackMobility` great-circle interpolation and checks the
positions in received reports against the prescribed track. It projects
positions to approximate local metres east and north near the equator.

The trace has 300 one-second samples per run. These samples cannot
establish an exact continuous-time minimum separation. This example
models no collision alarm and gives no estimate of collision probability.
