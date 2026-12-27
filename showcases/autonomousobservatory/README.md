# Autonomous Underwater Observatory

**Should the vehicle send the whole survey or make room for a warning?**
With 12 stations the 15 s queue produced a coastal warning in eight of eight paired
runs. With the 35 s queue the coast never issued one. At three stations either
policy worked, and discarding the first survey halved delivery. See the
[walkthrough](doc/index.rst) and [experiment record](../../audit/ocean/observatory.md).

| [Watch the front arrive](doc/front.mp4) | [Follow the warning back](doc/warning.mp4) |
|---|---|
| ![Sensors detect the warm front while the vehicle holds three earlier readings](doc/front.png) | ![The coastal station sends a warning to the buoy](doc/warning.png) |

## Run the experiment

From the repository root with the selected libraries built, use fresh directories.

```bash
source ./setenv
python3 showcases/autonomousobservatory/check.py --mode release --study --jobs 3 --output /tmp/observatory-release
python3 showcases/autonomousobservatory/check.py --mode debug --jobs 2 --output /tmp/observatory-debug
diff -u /tmp/observatory-{release,debug}/controls.csv
```

The default matrix checks twelve runs. The optional study adds 24 matched pairs.
Each run has a log, scalar file, vectors and a wire capture named
`<configuration>-0-observations.csv`. Use a fresh result directory when repeating
a configuration. To change the number of stations use the study runner, which
sets both `*.stations` and the complete `*.recorder.sourceModules` list.
The picture is arranged for the three-station control. For interactive runs use
[the Fusion style and palette](../../doc/project/guide/contribute.md#capture-qtenv-screenshots-and-video).

```bash
cd showcases/autonomousobservatory
QT_STYLE_OVERRIDE=Fusion ardora --release -u Qtenv -c Survey -r 0 --result-dir=/tmp/watch-observatory
```

## Follow one observation

```mermaid
flowchart LR
    S[Seabed stations] -->|Acoustic| R[Relay]
    R -->|Acoustic| A[Survey AUV]
    D[Dock] -->|Charge after confirmation| A
    B[Buoy] <-->|Clock exchange| A
    A -->|Offload on return| B
    B -->|Local handoff| V[Vessel]
    V -->|VDE-TER| C[Coastal base]
    C -->|Local handoff| G[Bridge]
    G -->|Ethernet| W[Coastal watch]
    W -->|Warning| G
    G -->|Cable| B
    B -->|Acoustic| T[Station 0]
```

The relay and vehicle run UDP observation gateways. The vessel and base station
use terrestrial VHF data exchange. Local handoffs have no separate link budget.
The warning travels over a separate Ethernet link to the buoy, then by acoustic
unicast. A dedicated destination port gives the original 41-byte observation
its warning meaning. The sentinel receives it without changing its sampling schedule.

In `Survey`, find source 1, sequence 1 at 21 s. Search for its entire hex string.
The recorder labels the sensor `sent`, then records ingress and egress for
relay 0 and vehicle 1. Stage 2 is buoy ingress. Shore logs `received` at
44.18584165 s. Follow stages 3 and 4 through the bridge and buoy to the
sentinel's `ingress5` at 44.217600697 s. No payload transformation is permitted.
The sensor's 0.00480816 J acquisition cost follows the
[device sensitivity calculation](../livingocean/PROGRAMME.md). The geometry,
80 kbit/s acoustic service, clocks, timing, load and battery are scenario choices.

The gateway requires both a completed mission and the fit-ready signal from the
[live clock trial](../oceanaccess/live.md). It uses simulation time for the service
window. The clock estimate is evaluated separately and does not discipline a physical
oscillator. The mobile relay is within radio range even after a mission refusal.
Consequently `ShortContact` tests whether a refused mission blocks **offload**.
It does not test whether an out-of-range collector can receive data.

## Charging and endurance

[efficiency.csv](efficiency.csv) contains approximate readings digitized from the
3% NaCl series of Inmaculada Casaucao and Alicia Triviño, [Figure 10, Energies 19, 3691](https://www.mdpi.com/1996-1073/19/15/3691#fig_body_display_010).
The [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) figure reports DC-to-DC efficiency at 21 °C with a fixed 25 mm gap and an 8.1 Ω load. In each
simulation a single operating point gives constant generator power. For example,
29.5 W × 0.818 gives 24.131 W while the confirmed berth supplies energy.
The difference is accounted as transfer loss outside the vehicle battery.
There is no interpolation, alignment model, charge taper or extra cell loss.
These approximate tank measurements constrain an input sensitivity study.
They cannot establish endurance of a particular vehicle at sea.

From the berth the vehicle must travel 40 m at 2 m/s. Its planner budgets 2 W
propulsion, 0.2 W hotel load and 0.15 W radio consumption, then adds an 8 J
reserve and a 25 J margin. The resulting target is 80 J. Starting with
17.3945 J at confirmation, the controller estimates the net charging rate as
24.131 − 0.35 W and requests 2.6326 s. The actual radio draws state-dependent
power. The checker integrates that consumption together with the other loads,
compares every recorded battery sample and checks the generated joules.
The 6.6 W operating point hits the five-second cap and the mission is refused.
In `Reserve` the vehicle returns and remains on standby. Its first post-charge
8 J crossing at 137.573 s is a measure of reserve endurance for this single sortie.
No shutdown, second sortie or mechanical docking reliability is inferred.

The other experiments isolate [peer reconstruction, instruments and CoAP](../cooperativesensing/README.md)
and [measured channels and synthetic modem performance](../../audit/ocean/physical.md).
They are separate controls. The integrated scenario uses a fixed relay and a
deterministic acoustic interface, with collision loss possible.
