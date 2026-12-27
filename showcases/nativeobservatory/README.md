# Observatory IV — one native collection window

All 512 instruments reached shore in the 91 s fleet run. Three of them
in each sector also provided the acoustic observations that let their
autonomous underwater vehicle (AUV) release its batch. Suppressing one
of those observations in a four-site control left all four reports on
the vehicle. The separation between collection and delivery matters
when replaying the results.

Run from the ARDORA root with INET built in the matching mode. Use a
fresh directory for each run. Substitute `debug` for `release` in both
commands to repeat the checks with the debug library.

```sh
source ./setenv
make MODE=release
python3 showcases/nativeobservatory/check.py --mode release --output /tmp/native-release
python3 showcases/nativeobservatory/check.py --verify /tmp/native-release
python3 showcases/nativeobservatory/mutations.py /tmp/native-release
```

The first Python command runs all eight cases, saves compact event logs
and checks the replay table against them. The second repeats the checks
offline. The last challenges the reader with ten invalid inventories,
four damaged traces and three explicit loss masks in temporary copies.

## Follow instrument 1

The [network](NativeObservatory.ned) creates eight independent acoustic
media in one simulation. Each contains 64 instruments, a vehicle and a
gateway receiver. Gateway 1 serves vehicles 1–4 and gateway 2 serves
5–8. Each gateway has four acoustic inputs and one serialized link to
the same shore application.

```mermaid
sequenceDiagram
    participant S as Instrument 1
    participant V as Vehicle 1
    participant G as Gateway 1
    participant H as Shore
    V->>S: VAPR sink advertisement
    S->>V: Timed anchor packet
    Note over V: Two other instruments also provide ranges
    S->>V: 36-byte reading through UWAN and VAPR
    Note over V: 89.9 s, solve position and check uncertainty
    V->>G: 64 readings in one acoustic group packet
    G->>H: Forward decoded and checked batch over wired channel
```

* At 30.95 s instrument 1 sends its scheduled departure time. The
  packet finishes arriving at 31.326251873 s. Subtract the frame time
  of 0.360454546 s to obtain the 15.797327 ms propagation delay. At
  1,500 m/s this gives a slant range of about 23.70 m.
* At 60 s instrument 1 offers a 15 °C reading. Its next slot starts at
  60.95 s. Vehicle 1 accepts the report at 61.326251873 s. Instrument
  512 reaches vehicle 8 at 89.853111776 s, before collection closes.
* At 89.9 s each vehicle [solves for position](../../src/ardora/applications/oceannavigation/Navigation.h)
  with the three received ranges and its pressure depth. An invalid
  solution or a position uncertainty norm above 0.25 m prevents offload.
  Gateway 1 decodes vehicle 1's batch at 90.428516169 s. Shore accepts
  it at 90.486964169 s, after 40 ms propagation and 18.448 ms
  serialization at 1 Mbit/s. The last batch arrives at 90.661964169 s.

## Assumptions behind the timing

These are stationary, local contact geometries. For one-based site
number `s`, vehicle number is `1 + (s - 1) % 8` and grid index is
`(s - 1) // 8`. Grid spacing is 5 m in east and south, with the
northwest corner at (−17.5, −17.5) m relative to the centre. Instruments
sit at depth 10 m. The vehicle sits at (1, −3, 7) m and the receiver at
(0, −30, 5) m in east, south and depth. The small cases use a centred
two-by-two grid instead. The northwest, northeast and southwest corners
are surveyed anchors. Their group packets use a common clock, one-way
propagation and known, unshifted departure slots. Range and depth
uncertainty inputs are 1 mm and 1 cm. The checker converts the vehicle
truth to north, east and depth and requires position error below 10 µm.
This tolerance checks timing arithmetic under ideal observations. The
pilot excludes motion, oscillator error and multipath.

The [UWAN and VAPR implementation](../nativeocean/README.md) runs over
INET dimensional acoustic radios with raw bytes. Only the sink advertises
a route during the window. Each source needs one neighbor in its 32-entry
routing table. The schedule uses 30 s cycles, 450 ms slot spacing, 40 ms
maximum propagation and 5 ms listen margins. The first cycle learns wake
times. The second carries the sink advertisement and navigation traffic.
The third carries readings. The vehicle transmits its batch in the fourth.
Each sector starts 25 ms after the previous sector, leaving time to
serialize a batch before the next arrives at the shared gateway.

Each 52,800 bit/s transmission has a 12-byte physical header, 43-byte
UWAN header, 2,320 padded payload bytes and four checksum bytes. A
14-byte group header, two batch bytes and 64 × 36 observation bytes fit
exactly. This large fixed frame is a synthetic capacity choice. The
11,520 Hz carrier, 4,160 Hz bandwidth, 1 µW transmitter, −120 dBm
in-band background, −63 dBm sensitivity and 3 dB signal-to-noise-and-
interference threshold exercise the direct acoustic model. These link
settings have no empirical modem qualification. Radios on different
media cannot interfere. MAC addresses and the local vehicle and gateway
routing IDs 513 and 514 repeat across sectors. Instrument IDs stay unique.

## What reached shore?

| Case | Offered | Accepted by AUV | At gateway | At shore | Condition |
|---|---:|---:|---:|---:|---|
| Small | 4 | 4 | 4 | 4 | One sector |
| NoRoute | 4 | 0 | 0 | 0 | Sink beacon deferred past the window |
| Alias | 4 | 0 | 0 | 0 | Fourth instrument uses the vehicle MAC address in the same sector |
| MissingAnchor | 4 | 4 | 0 | 0 | Two ranges leave the solution invalid |
| DeafGateway | 4 | 4 | 0 | 0 | Receiver sensitivity raised to −10 dBm |
| Peer | 4 | 4 | 4 | 4 | Independent Python encoder supplies site 1 |
| Malformed | 4 | 3 | 3 | 3 | AUV rejects the unsupported version from site 1 |
| Fleet | 512 | 512 | 512 | 512 | Eight isolated sectors in one run |

In `Alias`, the trace shows both transmitters using the same address during
setup. UWAN indexes wake predictions by sender MAC. The later schedule
replaces the earlier one. The sink transmits its advertisement, yet all
four route submissions fail. This illustrates why address reuse in the
fleet depends on physical isolation.

## Replay contract

[NativeContact](../../src/ardora/applications/nativeobservatory/NativeContact.cc)
transfers the [v2 observation](../../src/ardora/applications/observatoryfleet/Observation.h).
In network byte order, the four one-byte tags encode version, variable,
unit and validity. The next three unsigned 32-bit words encode source,
epoch and sequence. A 64-bit acquisition timestamp in ns precedes signed
32-bit millidegrees Celsius and unsigned 32-bit clock domain and mapping.
[The Python peer](check.py) independently packs and unpacks this format.
Its test record uses epoch 9, sequence 257, −7.512 °C, domain 3 and
mapping 5. The malformed trial changes version 2 to 3. This checks local
application interoperability only.

`sites.csv` records one line per instrument in ascending order. The
`site`, `vehicle` and `gateway` fields are one-based. The four timestamps
are seconds since simulation start, recorded to ns. `fix_error_m` gives
the error of that vehicle's fix and `wire_hex` preserves the offered
bytes. `read_sites(path)` validates IDs, timing, wire contents and stage
order. A replay may blank a failed stage and all later timestamps while
keeping the measured timing of surviving records. An omitted row is an
error. Offline verification also requires exact agreement with every
observed outcome.

Use the measured delay from offer to delivery, or mark the report lost
if delivery is blank. The [endurance study](../observatoryiv/) reuses
this contact sample. The acoustic hops execute here. The wired segment
is a scheduled channel, and subsequent voyages and repeated contacts
are service abstractions. A successful window cannot establish native
protocol performance over 90 days.
