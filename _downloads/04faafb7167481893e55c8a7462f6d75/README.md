# Charted underwater monitoring

Two underwater sensors send timestamped records to a surface buoy. The buoy
forwards them over Ethernet. When an observation is missing ashore, look
first for its sequence number at the buoy. A collision on the acoustic link
and a wait for a wired contact leave different traces there.

At `MarineObservationGateway` compare receipt and submission times for one
source and sequence. A long interval there points to the queue. If there is no
corresponding receipt, inspect the underwater radio before changing the
surface service.

The ship on the chart provides context. The first four comparisons change
the sensors or the buoy. [Shore feedback and scheduling](FEEDBACK.md) then
adds replies, retries, traffic classes and contact deadlines.

The [coastal observatory comparison](SurfaceObservatory.md) runs the same acoustic workload over independent wired UDP and VDE-TER surface paths.

Run `ardora -u Cmdenv -f survey-collection.ini` here to collect three temperature observations over the acoustic link while the survey vehicle follows the prepared waypoint mission. The bottom sensor stays at 30 m depth and the vehicle passes 20 m above it. The fixture records unique observations and their source-to-sink delay.

| Configuration | Change from the direct-path control |
|---|---|
| `DirectPathUdp` | Fixed sensors with separated acoustic arrivals |
| `ContendedAcoustic` | The second sensor starts 200 ms after the first. The equal-power acoustic frames overlap at the buoy. |
| `BufferedSurface` | The same acoustic arrivals reach the buoy, which can use its shore link from 20 s to 34 s. |
| `ChartedMobility` | The survey sensor follows the U5 synthetic track. The second sensor remains stationary. |

![Delivered observation records and mean delay by configuration](doc/comparison.png)

The chart uses the [prepared synthetic bathymetry and track](../../examples/underwatermobility). Its upper-left corner is the origin. East increases rightward and south downward at 1 pixel per metre. The survey sensor starts 20 m below the surface and reaches 30 m depth at the second waypoint. The bathymetry constrains offline track preparation. The acoustic link uses direct-path propagation with a threshold receiver.

Run the four cases from this directory with the ARDORA environment loaded:

```sh
result_dir=$(mktemp -d)
for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
    ardora -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
done
python3 analyze_gateway.py "$result_dir" --plot doc/comparison.png \
    --records "$result_dir/records.csv" > "$result_dir/metrics.csv"
```

In Qtenv, `ChartedMobility` shows the survey start and the planned track as a static overlay. The position vectors record actual movement in the simulation. The [verification record](../../doc/project/evidence/model/acoustic/gateway-results.md) gives the measured hop delays, counts and configuration limits.
