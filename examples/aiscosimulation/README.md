# Maritime co-simulation

A vessel receives a position report halfway through a controller step. Its
heading stays put. Before debugging the steering command, find the next
step boundary. That’s when ARDORA hands the external controller the reports
received during the interval.

The reference launcher connects the two processes over local TCP,
checks the final exchange and saves their output. Run once with
prescribed motion, then record and replay the feedback loop.

```mermaid
sequenceDiagram
    participant I as ARDORA
    participant P as Controller
    I->>P: HELLO and initial STATE records
    P-->>I: READY
    I->>P: STEP, STATE records, receiver-local REPORT records
    P-->>I: MOTION with one MOVE per vessel
    Note over I: Validate the whole batch before installing segments
    I->>P: FINISH with final states and reports
    P-->>I: FINISHED
```

## Record and repeat a turn

Follow the [Linux build instructions](../../README.md#build-and-run-on-linux)
through the debug build. In the same shell, run the following commands
from this example directory. Choose new output paths for each run.

```sh
python3 run_cosimulation.py --config MotionOnly --seed 0 --output-dir motion-output
python3 run_cosimulation.py --config ClosedLoopOperational --seed 23 --output-dir record-output --record session.jsonl
python3 run_cosimulation.py --config ClosedLoopOperational --seed 23 --output-dir replay-output --replay session.jsonl
python3 run_cosimulation.py --compare record-output replay-output
```

Coordinates use the scene's anchored tangent plane. A controlled vessel keeps
its configured velocity until the first barrier. At each subsequent barrier,
the controller receives the endpoint state and the preceding interval's
receiver-local reports, then supplies one velocity and grid heading per
vessel. Grid heading is clockwise from the scene's north axis. Body heading and
velocity can differ.

The two processes exchange ASCII lines. Tabs separate the fields and a line
feed ends each line. Follow one exchange in order.

`HELLO` gives the version, time scale, step length, step count, geographic
reference point and number of initial states. Each `STATE` gives a vessel
identifier, its Maritime Mobile Service Identity (MMSI), position, velocity
and heading relative to the grid. `READY` acknowledges that starting state.

`STEP` gives the step number, the time in simulation ticks and the numbers of
states and reports to follow. A `REPORT` identifies the receiver and gives the
delivery and arrival ticks, physical frequency and logical AIS bits. In reply,
`MOTION` contains one `MOVE` per controlled vessel.

`FINISH` has the same timing and count fields as `STEP`. `FINISHED`
acknowledges the last tick. The [implementation
plan](../../plan/done/ais-external-research-interfaces.md#c14--add-bounded-fixed-step-maritime-controller-exchange)
defines field limits and the format of numbers.

Recording and replay use the `ClosedLoopOperational` fixture. Replay checks the
launched build and fixture hashes. Keep the same installed OMNeT++ libraries,
NED dependency tree, feature configuration and launch environment. Compare the
two accepted output directories after both runs succeed.

Each launch retains stdout, stderr and the complete wire exchanges in the
output directory. Operational record and replay also retain the original
observation file and its normalized CSV export. The recorder publishes the
session transcript after both processes reach the final tick, the observer
confirms completion, and the export succeeds. Comparison checks each
export against its own observations before comparing the two runs. It
permits different run IDs and original source locations.

An external peer can listen on an IPv4 loopback port and supply that port
with `--*.coordinator.peerPort=<port>` when running ARDORA. Read each full
declared batch before replying. See [reference_peer.py](reference_peer.py)
for an example of a policy driven by reports from each vessel's own receiver.

Run the Python tests with `python3 -m unittest discover -s . -p test_cosimulation.py`.
Set `INET_AIS_COSIM_INTEGRATION=1` to include tests that launch the ARDORA
debug build and the external peer.
