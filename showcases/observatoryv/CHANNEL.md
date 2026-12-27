# Observatory V acoustic service

`Channel.h` is a standalone, reduced research model for the observatory's 20-minute service windows. It is not an OMNeT++ simulation or a validation of T-Lohi, DACAP or Slotted FAMA. The native implementations have packet-level control, observation, half-duplex and timeout behavior that this service does not reproduce. ARDORA implements tone access and Slotted FAMA under `src/ardora/linklayer/acoustictlohi` and `acousticfama`; DACAP is deferred in the U10 plan. The native acoustic medium also offers sound-speed propagation, frequency-dependent loss, background noise, multipath, packet-error tables and imported arrival timelines. These depend on OMNeT++ and are not linked by this header.

Each input is one 32-byte attempt from a stationary site at 50 m depth to a surface vehicle. Positions are metres at the beginning of the specified offset segment, velocity is metres/second, and the optional `offset` is seconds. The output follows input order; delay is elapsed time from the window start to the end of reception, including scheduled waiting, and joules is sender energy even on failure. Scheduling uses the seed, tick, site and vehicle IDs; identities must be unique for distinct simultaneous attempts. The offset can separate copies: with the intended 600 m geometry ordinary data starts by approximately 106 s, so the campaign offset of 120 s places a second copy after the first. Offsets and unusually distant endpoints can exceed the 1200 s service window, in which case delivery fails. No retry or persistent queue is modeled.

The synthetic depth profile is `1494.75 + 0.01 * depth + 5 * sin(0.13 * tick)` m/s; the straight path uses its 25 m mean depth. The vehicle moves linearly to its transmit-time location, which is held fixed during the short arrival. Loss uses the native model's 20 kHz Thorp formula and 1.5 spreading exponent, while Doppler uses its radial-speed penalty with a selected 20 Hz coherence bandwidth. Rates adapt to range: 2000, 1000 or 500 bit/s below 250 m, below 500 m, or farther away. A delayed 20%-power surface echo contributes self-interference and can interfere with other receptions. Noise is a time-varying normalized power floor, not a calibrated sound-pressure spectrum. Overlapping arrivals from senders within 600 m are summed conservatively for the entire target frame; the receiver captures based on this worst-case sum and a synthetic SINR-dependent success draw. Spatial cells and sorted departure times limit the candidate search. No sources beyond the 600 m horizon are included.

The three access choices are **approximations** under a common 100 s offered-load window:

- 0: a tone round and random backoff, inspired by T-Lohi;
- 1: a range-dependent handshake guard, inspired by DACAP;
- 2: two-second slot alignment and a four-second guard, inspired by Slotted FAMA.

Control collisions, packet-level reservation, sensing and acknowledgments are not simulated. Consequently the measurements below compare these scheduling abstractions, not the native MACs or protocol performance in general. Sender energy assumes an illustrative 1 mW transmit draw and 0.2 mW exchange draw, including control and round-trip propagation but excluding idle time before an attempt. These are research assumptions, not a modem calibration; the results do not include vehicle receiver or propulsion energy.

Run the matched workload and controls from the repository root:

```sh
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc showcases/observatoryv/channel_test.cc -o /tmp/observatoryv-channel-test
/tmp/observatoryv-channel-test
```

The test uses the same 64 senders, four destination identities, 100 windows, geometry and seed for each profile. Throughput divides delivered payload bytes by the full 120,000 s simulated time; latency averages delivered messages, and Jain fairness uses per-sender delivery counts. One execution produced:

| Profile | Delivered / 6400 | Payload bytes/s | Mean delay s | Fairness | J/attempt |
|---|---:|---:|---:|---:|---:|
| Tone | 5210 | 1.389 | 51.87 | 0.9978 | 0.000260 |
| Distance | 5212 | 1.390 | 51.68 | 0.9975 | 0.000344 |
| Slotted | 1810 | 0.483 | 54.91 | 0.9695 | 0.000404 |

The slotted profile's lower result is driven by synchronized data starts in this approximation; no protocol ranking should be inferred. Controls also check deterministic results, input ordering, invalid geometry, moving and distant receivers, finite-window failure and reduced delivery under interference. Removing interference from a temporary copy caused the crowd control to fail. These controls are not calibration or comparison against native acoustic fixtures.
