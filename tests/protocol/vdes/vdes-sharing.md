# Terrestrial and satellite sharing

A vessel has a satellite assignment. To predict whether it will reply on
time, check the terrestrial grants it heard as well. A grant addressed to a
different vessel can cover the same resource.

Pair A carries bulletin discovery, random access and assignments. A pair-C data assignment identifies its DC and acknowledgment subchannel on the shared band's resource map. The satellite applies one half-duplex schedule across both pairs. A vessel monitors applicable terrestrial maps regardless of which shore serves it. At shared-band uplink admission it checks fixed resources and decoded assignments, including DSCH renewals.

```mermaid
sequenceDiagram
    participant Foreign shore
    participant Satellite
    participant Vessel
    Satellite->>Vessel: Pair A ASC, #12 assigns pair-C DC1
    Foreign shore->>Vessel: Lower terrestrial ASC, #4 overlaps the future shared ACK
    Satellite->>Vessel: Pair C, 100 kHz mode-28 downlink
    Note over Vessel: The decoded TER assignment protects the shared uplink
    Satellite->>Vessel: Later grant on pair A and retry on pair C
    Vessel->>Satellite: Pair C DSCH, #29 at a clear opportunity
```

In the first default subframe, DC1 starts at slot 210 and its acknowledgment starts at slot 605. A mode-28 frame uses 90 mapped slots and 2.392 seconds of RF. The ship transmits #29 with Link ID 20 on the 50 kHz shared lower band. An otherwise matching #29 on pair A has no effect on a pair-C assignment.

| Fixture | Evidence |
|---|---|
| `M20922VdesSharedMode28` | Tests clear shared downlink, foreign-shore assignment protection, exact propagation of the shared acknowledgment, an injected acknowledgment on pair A and eventual recovery. After an initial assignment expires, a separate pair of runs compares a decoded DSCH renewal with a control without the renewal. |
| `M20922VdesTerSatelliteSharing` | Checks default upper-band delivery and a live lower-band assignment during a Link 21 uplink. |
| `M20922VdesSharedInterference` | Applies actual 100 kHz upper-band terrestrial RF during the shared downlink. The monitor compares 89 terrestrial frames at 1 and 10 km with co-channel, separated-frequency and satellite-data-off controls. Near threshold a 90-degree dipole rotation restores co-channel reception in this geometry. |

Coverage is limited to the configured pair-A and pair-C maps, functional scalar reception and the named resources. The fixtures do not establish quantitative partial-band behavior.

### Elevation and terrestrial reception

The final four geometries in each traffic condition keep the slant range
at 1,200 km and the terrestrial monitor at 1 km. The satellite is 30°, 50°,
65° or 80° above the local horizon. The test checks the received power
against free-space loss and the gain of a vertical short dipole. It then
estimates central 4 kHz power flux density using white chips at 72 kchip/s
and compares it with the ITU-R M.2092-2 §A1-2.1 mask referenced by §A6-4.

The two lower angles deliberately exceed the estimated limit. The two
higher angles fall within it. In all four cases the near-threshold receiver
loses all 89 co-channel terrestrial frames and receives all 89 with the
satellite data disabled or separated in frequency. The scalar model
supports a reception comparison under these assumptions. It provides
no direct spectral measurement.

## Two ships sharing the satellite data band

Runs 15–20 of `M20922VdesSharedMode28` use a duplex shore bulletin.
Runs 21–26 repeat the comparison with the default map. The two ships
are 1 km apart. At 125 s one submits 17 bytes to the other. The
terrestrial sender uses only random access slots, with a separate
random stream to keep its selection independent of satellite traffic.
The satellite sends a 500-byte segment to a third ship.

| Runs | Satellite data | Terrestrial power | Receiver observation |
|---|---|---|---|
| 15, 21 | None | 8 µW | All 17 bytes arrive. |
| 16, 22 | 12.5 W | 8 µW | The satellite segment arrives. The terrestrial message is lost. |
| 17, 23 | 6.25 W | 8 µW | Both arrive during shared operation. |
| 18, 24 | 12.5 W | 16 µW | Both arrive during shared operation. |
| 19, 25 | 12.5 W | 12.5 W | Both arrive during shared operation. |
| 20, 26 | 12.5 W | 8 µW | The sender detects the satellite burst and transmits later. Both arrive. |

Runs 27 and 28 repeat 16 and 22 on satellite-exclusive pair A. Both
services deliver with the same satellite power and start time. The
terrestrial burst still falls inside the satellite arrival interval.
The grant changes from Link 28 on logical channel 27 to Link 25 on
logical channel 3. The lower-band bulletin check covers all four
Link 11 fragments each minute in the controlled cases.

The first five rows and runs 27–28 use a raised detection threshold of −85 dBm at the
terrestrial sender to expose a hidden transmitter. The final row restores
−109 dBm. The receiving ship stays at −109 dBm throughout. The weak powers
bracket a modeled reception threshold. They are experimental controls.
At 54.4° elevation the estimated flux is within the mask for both satellite
powers. The loss at 12.5 W illustrates why a separate service check matters.

## Coordinated pair C exclusions

Runs 29–51 start with a preference for shared pair C. The satellite
receives a recurring list of terrestrial slots before the simulation.
It checks the entire possible arrival interval, including the 2 ms
transmit advance and propagation to the most distant supported ship.
For the first data burst this covers slots 209 through 300. The
reservation list is empty by default.

| Runs | What to compare |
|---|---|
| 29–30 | Channel 2024 bulletin fragments inside and before the interval select A and C respectively. |
| 31–32, 39–40 | Protecting slot 258 restores the 17 bytes lost in 16, 22, 37 and 38 at 1 and 10 km. |
| 33–36 | Single-slot exclusions at 208, 209, 300 and 301 select C, A, A and C. |
| 37–38, 41–44 | At 10 km and 0.8 mW, compare 54.4°, 65° and 80° with no exclusions. |
| 45–46, 50–51 | At 1.6 mW, change receiver sensitivity from −105 to −109 dBm. |
| 47–48 | Both services deliver at 12.5 W terrestrial power. |
| 49 | Check both fragments and the 900-byte segment after the switch to A. |

The probe reads the A and C channel pairs and slot maps from the
transmitted satellite bulletin. It checks grants against actual data
times and frequencies in both directions. The configured exclusions
model prior coordination. A newly issued shore grant could still
conflict with an unreserved satellite burst.

## Live grants and footprint bounds

In `M20922VdesSharedMode28`, runs 52–55 and 60 leave the recurring
calendar empty. The satellite receives the shore station's upper-band
grant interval via `coordinatedShoreMac`, an optional ideal backhaul.
The terrestrial receiver must reconstruct 1,500 bytes on lane 1.

| Run | What distinguishes the case |
|---|---|
| 52 | Terrestrial delivery without satellite data. |
| 53 | Advance notice makes the satellite choose A before the first assignment. |
| 54 | The shore grant expires before the first C burst. |
| 55 | Notice after the assignment suppresses the first burst. Data arrives on C at the next opportunity. The dual-service receiver sends no satellite confirmation. |
| 60 | A satellite-only recipient reports the suppressed and received bursts separately. |

Runs 56–59, 61 and 62 supply a positive `minimumSlantRange` and a
`minimumElevation`. They bound the estimated peak flux over the
protected footprint. At 1,200 km and 12.5 W, 54.2° selects A and
54.4° allows C. Reducing the range to 1,180 km at 54.4° selects A.
Halving power at 54.2° and 1,200 km permits C. The default zero range
leaves this guard disabled for scenarios without footprint information.

In `M20922VdesTerSatelliteSharing`, runs 0–1 check default upper-band
access and delivery at the addressed ship. Runs 2–4 move the comparison
to the lower band. A live assignment places a ship-to-shore fragment in
slot 4262. A second ship starts its satellite transfer in 4264. Without
the assignment the satellite transfer starts in 4262.

## Comparing policies without a terrestrial schedule

`M20922VdesUncoordinatedSharing` repeats the same 24 default-map
messages under nine satellite policies. The satellite has no shore feed
or reservation calendar. Each group starts with satellite data off,
then uses shared pair C at 12.5, 6.25, 4.6875 and 3.125 W, followed by
exclusive pair A at 12.5 W. The last three runs prefer pair C with
`requireSharedDownlinkPowerLimit` enabled. An unknown ceiling and a
3.125 W ceiling at 12.5 W must reproduce the forced pair A trace. At
3.125 W with that same ceiling, the trace must match shared pair C,
including the losses in profiles 4 and 5. The eight access seeds repeat
at each operating point.

The post-run checker compares actual slots and arrival times before
comparing deliveries. It distinguishes a message already in reception
from one starting during satellite interference. It reports application
delay, consecutive losses and satellite goodput. The expected service
outcomes are regression checks for these link settings. M.2092-2
§A1-2.1 gives a flux limit without a packet-loss threshold.

| Profile | Distance | Terrestrial power | Runs |
|---|---:|---:|---|
| 0 | 1 km | 8 µW | 0–71 |
| 1 | 1 km | 16 µW | 72–143 |
| 2 | 10 km | 0.8 mW | 144–215 |
| 3 | 1 km | 4 µW | 216–287 |
| 4 | 1 km | 3 µW | 288–359 |
| 5 | 1 km | 2 µW | 360–431 |

Compare runs 227–229 on the 4 µW link with access seed 702.
Message 1 starts before the satellite burst and message 6 starts during
a retry. At 6.25 W both must be lost. At 4.6875 W only message 1 of
the two must arrive. At 3.125 W both must arrive. The satellite receiver
must still receive all three 900-byte segments at the same times.
See the [matched results and limits](../../../audit/baseline/v55.md).
