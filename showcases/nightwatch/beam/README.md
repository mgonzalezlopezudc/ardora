# Light Curtain

[Follow the experiment in Qtenv with annotated stops and captures](../doc/beam.rst).

A survey vehicle carries a lamp past a fixed underwater logger. On its first
pass it rises across the logger's depth, then turns back through the same depth
and retreats into the distance. The lamp always points horizontally toward +x.
The logger faces -x. Which packets survive if the same optical power is spread
across a wider beam?

Run Narrow and Wide with identical movement, traffic, seed, receiver and water.
Only the beam half-angle changes, from 8 to 25 degrees. The 25-degree beam
captures more of the crossing. However, spreading 1 W across its larger solid
angle reduces received power. During the retreat it falls below the receiver's
1 µW sensitivity sooner. A narrow beam can therefore lose nearby observations
while delivering some farther-away ones. The path loss model uses a conical
beam, projected receiver aperture and exponential extinction. A finite receiver
field of view also applies. The logger has a 60-degree half-angle here.

Each configuration offers 21 UDP packets, one at 0.5 s and then every second
through 20.5 s. In the recorded release runs, Narrow delivered 8 (sequences 4,
5, 14–19), and Wide delivered 14 (sequences 1–8 and 11–16). Wide alone
receives 1–3, 6–8 and 11–13. Narrow alone receives 17–19. The sequences are
zero-based. The counts measure **application sink deliveries**. To diagnose
individual optical reception decisions, inspect the radio as well. The
send and receive times and the transmitter's position at each send are in
`trace.json`. Both runs follow the same synthetic track.

## Run and regenerate

Activate an ARDORA environment with `ardora` on PATH, then run these
commands from this directory.

```sh
ardora --release -u Cmdenv -c Narrow -r 0
ardora --release -u Cmdenv -c Wide -r 0
python3 trace.py          # fresh runs in temporary result directories, replace trace.json
python3 trace.py --check  # fresh runs and compare with trace.json
```

The extraction checks that both runs reach 21 s, validates the 16-byte offered
packet times and sink sequence/byte vectors, and requires the recorded sequence
sets. It checks run identity, reads the beam angle and logger pose from the
effective scalar parameters, and verifies that the two runs differ only in
their beam angle. It compares all saved times and positions in check mode. Run 0 uses
seed set 0, no warmup, and the same deterministic offered traffic in both
cases. The run continues for 0.5 s after the last offered packet. The
recorded baseline used OMNeT++ 6.5.0, INET 4.8.0 and ARDORA release libraries.

`omnetpp.ini` instantiates the existing `OpticalSurvey` network from
`examples/underwateroptical/OpticalSurvey.ned`. `track.trace` is its 3D
BonnMotion-format transmitter path. The path-loss calculation is implemented
in `src/ardora/physicallayer/wireless/optical/OpticalPathLoss.cc`. Final optical
receiver decisions are in `src/ardora/physicallayer/wireless/opticalradio/`.
The configured uniform extinction is 0.1 m⁻¹, aperture area 0.01 m², and
minimum model distance 5 m. The model omits background light, obstacle loss and
scattering, and this example has no competing transmitters. These results
apply to this geometry, receiver sensitivity and water profile. Establishing
the range of a real modem would require measurements.
