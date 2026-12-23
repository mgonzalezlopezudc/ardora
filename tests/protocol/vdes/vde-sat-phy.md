# Satellite VDE packet PHY and geometry

The initial profile uses pair A from M.2092-2 Table 64. Its uplink is 157.3125 MHz and its downlink is 161.9125 MHz, both 50 kHz wide. The transmitter separates the decoded information block from the symbol count. Link ID 20 occupies five nominal slots and transmits 263 symbols at 2.1 ksym/s. Link ID 32 occupies 15 nominal slots and transmits 1,645 symbols at 4.2 ksym/s. Packet bytes encode the satellite message and CRC. The model supplies the resource's physical mode separately.

The reference timing starts uplink RF at the nominal UTC boundary and downlink RF 2 ms before it. At a 600 km slant range, one propagation delay is approximately 2.001385 ms. The downlink therefore arrives about 1.385 µs after the nominal boundary and the uplink arrives about 2.001385 ms after it. The fixture repeats that exchange across a minute boundary.

```mermaid
sequenceDiagram
    participant Ship
    participant Satellite
    Satellite-->>Ship: Mode 32 starts at T minus 2 ms
    Ship-->>Satellite: Mode 20 starts at T
    Note over Ship,Satellite: Each arrival includes one slant-range propagation delay
```

Satellite-inclusive paths use the same WGS84 ECEF frame for propagation, blockage, and geographic reporting. The path-loss module tests the minimum squared ellipsoid-scaled distance along the segment and disables received power for an obstructed path or a path beyond 3,000 km. A scaled squared-norm tolerance of (10^{-10}) covers rounding at surface endpoints. The range comparison allows a micrometer of floating-point tolerance at the inclusive boundary. The radio medium samples geometry at its normal packet-level propagation calculation.

The fixtures check literal network-order blocks and CRCs for SBB Message 1 and short uplink Message 23. They also check received power against independent Friis calculations, the inclusive equatorial range boundary, a moving horizon crossing, and reception loss and recovery during equal-power downlink interference. The selected receiver and propagation settings establish functional RF behavior.

## Overlapping bulletin starts

[M20922VdeSatInterference](M20922VdeSatInterference.test) sends a bulletin
start from satellite 7, version 291, and another from satellite 8, version
291, on separate transmitters at the same simulated position. Satellite 7
sends version 292 ten seconds after its first transmission. The ship must
decode that clear version in every run. The probe checks the identity
and arrival end time of each decoded packet, including the clear control.

| Run | Start of satellite 8 relative to satellite 7 | Relative power | Decoded satellite IDs before the clear control |
|---|---|---:|---|
| 0 | One simulation tick later | 0 dB | Neither |
| 1 | One simulation tick later | −30 dB | 7 |
| 2 | 50 ms later | 0 dB | 7 |
| 3 | 500 ms later | 0 dB | 7, then 8 |

Each burst lasts about 392 ms. Run 2 therefore still overlaps, while run 3
shows that both identities can reach the same receiver separately. The
offsets and power ratios are fixture choices. The table records the
packet receiver's behavior, without assigning a cause to the change
between runs 0 and 2.

M.2092-2 A5-2.5.2 and A6-5 discuss detecting overlapping waveforms using
direct sequence spreading. The fixture observes decoded Message 1 packets.
It exposes neither spreading-code correlations nor a separate detection
event for each signal. These results cannot establish simultaneous
waveform detection or the subsequent choice of a satellite.
