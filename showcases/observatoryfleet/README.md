# Autonomous Underwater Observatory II

Can four collectors keep shore informed for a month with one charging berth?
Start with the [visual guide](doc/index.rst), open the [offline comparison](doc/results.html)
in a browser or inspect the [study and tables](../../audit/ocean/deployment.md).

From the repository root with ARDORA built, use a fresh output directory.

```sh
source ./setenv
python3 showcases/observatoryfleet/check.py --mode release --jobs 4 --study --output /tmp/fleet-study
python3 showcases/observatoryfleet/dashboard.py /tmp/fleet-study/trials.csv /tmp/fleet-study/results.html
diff -u audit/ocean/deployment/trials.csv /tmp/fleet-study/trials.csv
```

Omit `--study` for nine 512-instrument controls. Substitute `debug` to test
the debug library. Each folder retains the event and mission tables, run log
and simulation scalars. The reducer checks assignments, the exclusive FIFO
berth, vehicle and sensor energy, report counts, delivery, threshold events,
navigation controls and the 30-day cutoff. `differences.csv` uses matched
seeds. `results.html` embeds all 72 trial rows needed for the interactive view.

With `--study`, each policy and fleet size runs its eight seeds in one
Cmdenv process. Each repetition builds a fresh network. Its run number and
scalar filename suffix match the seed, so the scalar file for
`Resilient-128-7` is `Resilient-#7.sca`. The process startup log is
`Resilient-128.log` beside the run folders. Single controls still use run 0.

For the recordings, set Qtenv to Fusion and reset its palette to Fusion colors.

```sh
cd showcases/observatoryfleet
QT_STYLE_OVERRIDE=Fusion ardora --release -u Qtenv -c Watch -r 0 --result-dir=/tmp/watch-fleet
```

Play through 1,800 s for dispatch. Advance to 1,039,440 s and resume normal
playback to see failover while both radio links are down. The drawing groups
instruments by sector. The icons identify roles and display counters, while
the simulated vehicle positions evolve along the survey line.

The fleet is a discrete-event service model. Use [oceanphysics](../oceanphysics/README.md)
for individual receptions and [oceanrouting](../oceanrouting/README.md)
for relay behavior. Fleet results do not depend on fitting these packet experiments.
