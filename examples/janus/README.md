# JANUS underwater communication

At 100 ms a sound pulse could already have crossed the 150 m from the
sensor to the buoy. The sensor hasn’t even started sending its eight-byte
JANUS baseline.

Start the clock before the modem listens. Allow 2.2 s for listening, 1.1 s
for the frame and 100 ms for propagation. Look for the first delivery at
3.4 s.

JANUS is a common acoustic signalling format. `JanusApplication` queues the
message and `JanusMac` listens before releasing it to `JanusRadio`. At the
buoy measure the delay between the start of reception and delivery. The
receiver needs the entire frame.

Run `ardora --release -u Cmdenv -c PointToPoint -r 0` from this
directory after [building ARDORA](../../README.md#build-and-run-on-linux).
Locate those three intervals. The remaining examples keep the
original JANUS band and an unextended baseline while changing
what the sender hears or announces.

| Config | What to observe |
| --- | --- |
| `PointToPoint` | A sensor 150 m below a buoy sends its first baseline at 2.2 s. The signal arrives 100 ms later and the buoy delivers it at 3.4 s. |
| `Contention` | Two sensors start 0.5 s apart and share a listener. The second sensor's last initial observation overlaps the first sensor's transmission. Compare its energy-busy windows with the later departures. |
| `AdaptiveBackground` | The point-to-point sender estimates the background from the first 22 windows. Inspect the `backgroundEstimate` vector. |
| `SingleRepeat` | The sensor queues a pair at 0 s. Its announcement departs at 2.2 s, and its follow-up departs at 11.2 s. The buoy delivers them at 3.4 s and 12.4 s. |
| `MobileNodes` | The transmitter moves between stationary points 150 m and 300 m from the buoy. Compare the first two propagation delays, 100 ms and 200 ms. |

Use radio departure and arrival events to measure propagation delay. MAC channel power and busy vectors show how sensed energy affects access. The `baselineReceived:count` scalar records valid deliveries at each application.

`SingleRepeat` enables `announceSingleRepeat` on the source application and `singleRepeatService` on its MAC. The application queues one pair. Its observation must fit in the 26 bits left after the announcement's schedule field. The MAC owns the departure time and uses fixed background sensing for this service.

The configured 1 µW is an equivalent reference-distance power. These configurations demonstrate the simulation's timing and interference rules. Prediction of modem range requires a calibrated acoustic model.
