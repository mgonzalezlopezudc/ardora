# Underwater mobility and bathymetry

A vehicle dives from 20 to 40 m and stays on the same pixel. A drifting
vehicle in a 0.2 m/s current moves 10 m across the chart in 50 s. Which
coordinates do you need to see both movements?

Start with `Drift` in `omnetpp.ini`, then switch to `Vertical`. Compare the
horizontal track with the depth trace.

`Survey` follows a prepared three-dimensional path. Only this path appears
in orange on the chart. The buoy at the surface and a fixed sensor 100 m
below it provide reference points. These runs model motion alone. A separate
acoustic propagation test uses the same prepared mobility model.

The 300 m square grid uses the synthetic local frame `synthetic-east-south-up`:
x is east, y south, z up, and the surface is z=0. Depth is positive down.
Grid values are cell-centred and are research input, not measured seabed or
ground truth. Each prepared trajectory has been checked over every segment
against the grid with 1 m clearance, and the fixed sensor is at (250,250,-100)
in a 120 m deep cell. The grid and current are invented, have no geographic
datum, and are not for navigation or safety decisions. No continuous runtime
seabed enforcement, hydrodynamics, current-field realism, or seabed acoustic
reflection is implied. A real geographic grid needs a documented datum and
conversion to the same horizontal frame and local surface; an unresolved
vertical datum is not a valid zero-offset assumption.

See [example preparation](../../examples/underwatermobility/README.md)
for reproducible commands, inputs, and a depth cross-section. The chart and
path are static graphics; moving mobility getters are not bound to canvas
redraws. No OSG renderer is needed.

## Waypoint survey mission

Open `waypoint-mission.ini` for the mobility-only survey. The vehicle moves 20 m east at 2 m/s, dwells for 3 s, then moves 10 m south to its final position at 18 s. It stays there through the 26 s horizon. The depth is 10 m along the entire track.

The trace was generated from waypoints (50, 50), (70, 50) and (70, 60) in the example's local frame, with 1 m minimum bathymetry clearance. The same track generator can prepare other routes. [Survey generation instructions](../../examples/underwatermobility/README.md#generate-a-waypoint-survey)

## Live propulsion accounting

In `livepropulsion.ini` both vehicles reach the sampling site after 10 s.
Follow the clock from there. `Timeout` waits the full 3 s at the site, travels
for another 5 s and parks at 18 s.

In `EarlyCompletion` the vehicle gets a local signal after 2 s that sampling
is complete. It follows an alternative route that also takes 5 s and parks at
17 s. Compare the energy spent during the extra second of waiting.

The mission phase drives a 4 W moving load and a 1 W sampling load.
The electrical storage reports 63 J used after timeout and 62 J after
early completion. Both totals hold through 26 s. The loads are synthetic.

![Recorded mission phases, power demand and cumulative energy for both runs](doc/live-propulsion.png)

Run both configurations and reproduce the figure with Matplotlib.

```sh
ardora -u Cmdenv -f livepropulsion.ini -c Timeout -r 0
ardora -u Cmdenv -f livepropulsion.ini -c EarlyCompletion -r 0
opp_scavetool x 'results/Timeout-#0.vec' 'results/EarlyCompletion-#0.vec' -F CSV-R -o /tmp/live-propulsion.csv
python3 plot_live_propulsion.py /tmp/live-propulsion.csv /tmp/live-propulsion.png
```
