# Observatory VII: packet-level access comparison

This experiment offers the same identified readings from two sensors to one
sink through seven access profiles on the ARDORA dimensional acoustic medium.
It measures packet exchanges and radio-state electrical demand, not the
full observatory fleet. The profiles are research subsets, not claims of
protocol conformance or interoperability. The [run record](../../../audit/ocean/vii/mac/README.md)
contains results and qualifications.

## Reproduce

Activate the project's pinned OMNeT++ and INET pair and use existing, matching
ARDORA and INET builds. The runner compiles its two experiment modules into a
separate library in the output directory; it does not rebuild or overwrite the
ARDORA library. Each command needs a fresh or empty output directory.

```sh
source ./setenv
python3 showcases/observatoryvii/mac/benchmark.py --mode release --jobs 3 \
  --seeds 3 --output /tmp/vii-mac-run
python3 showcases/observatoryvii/mac/verify_recordings.py /tmp/vii-mac-run
python3 showcases/observatoryvii/mac/controls.py --mode release \
  --library-dir /tmp/vii-mac-run --output /tmp/vii-mac-controls
```

A separate [900 s, 24-reading contact check](../../../audit/ocean/vii/mac/README.md#a-900-second-contact-quota)
uses the same plugin and reports measured receipts alongside the quota.

Use `--mode debug` with debug versions of both libraries and a separate output.
`--profiles`, `--cases`, and `--seeds` select a subset. Each run retains its
command, complete log, scalars and vectors; the manifest records source hashes,
build command, paths, mode and horizon. Logs and scalar configuration lines
record the effective parameters and seed. Run 0 selects the first inherited
iteration; the explicit `--seed-set` selects each independent repetition.

## What runs

The common service is based on Observatory VI's `ReadingService`. A reading
has 32 bytes and an 8-byte private identity header, carried in IPv4/UDP. Each
sensor maintains an eight-reading FIFO, submits the oldest, awaits an application
ACK, waits 60 s before retrying and attempts at most four times. The sink
recognizes identities and ACKs duplicates. In distance mode a retry starts with
a new request. For profiles with link acknowledgments this application ACK is
additional traffic, not a MAC ACK. The application timeout starts at submission
and therefore includes all lower queues and handshakes. A full horizon can end
with readings still queued; these are reported separately from failures.

| Profile | Mechanism and scope |
|---|---|
| Aloha | Native `AcousticInterface`, immediate unslotted access. Reliability comes from the common application service. |
| Distance | Native ALOHA interface with VI's application-level RTS/CTS and distance-dependent wait, WARNING and bounded retries. This DACAP-inspired service has conservative overhearing, grant expiry and a fixed control-airtime assumption; it omits the full published priority and collision/timeout machinery. See the [VI description](../../observatoryvi/native/README.md) and [Peleato and Stojanovic](https://bpb-us-e1.wpmucdn.com/sites.northeastern.edu/dist/d/10834/files/2025/10/borja-commlet.pdf), §§II–III. |
| Tone | Native `AcousticToneAccessMac`, ideal synchronized binary contention, pilot tones and random backoff. Its restricted T-Lohi-inspired model is not a full implementation of [Syed, Ye and Heidemann](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf), §III. The [detector qualification](../../../doc/project/evidence/model/acoustic/t-lohi-design.md) explains why binary energy sensing cannot count arbitrary contenders. |
| Fama | Native `AcousticFamaMac`, ideal shared slots and private RTS/CTS/DATA/ACK frames with bounded retries; the application ACK itself requires another exchange. See [FAMA](../../acousticfama/README.md) and its [framing and timing qualification](../../../doc/project/evidence/model/acoustic/slotted-fama-design.md). |
| Tdma | Native `AcousticTdmaInterface` with three-station, 1 s slots: sink, sensor A and sensor B own phases 0, 1 and 2 s in a 3 s cycle. One frame is released per owned slot, including ACKs. This is a fixed ideal-clock schedule with a 100 ms guard, not an adaptive MAC; it validates the configured maximum frame fits within its slot. See the [five-MAC comparison](../../acousticfama/CONTENTION.md). |
| Rmac | Native IPv4 `RMacInterface`, with setup discovery, schedule exchange, single-frame reservations and link retries, plus the common application ACK. Setup slots are 2 s, 3 nodes; period 6 s, listen 1.2 s, phases 0/2/4 s. See [R-MAC implementation and differences](../../rmac/README.md) and [Xie and Cui](https://citeseerx.ist.psu.edu/document?doi=ab82713ef9be5cb9cc810ac1248a65e2eef00d7d&repid=rep1&type=pdf). |
| Uwan | The existing native schedule-learning `Uwan` is adapted locally to accept and deliver IPv4 rather than the native ocean-routing service. It retains its SYNC, HELLO, predicted wake windows, sleep and fixed padded frames; the native service's departure freshness callback is absent. IPv4 payload frames are received as broadcasts and filtered by IPv4. There is no link DATA ACK. Its private PHY registration and frame profile are experimental. See [UWAN experiments](../../oceanmac/README.md) and [Rodoplu and Park](https://www.scribd.com/document/95305358/10-1-1-99-7082), §II. |

The local UWAN adaptation is a copy of `src/ardora/linklayer/oceanmac/Uwan.cc`;
it must be rechecked against that source if the latter changes. Distance is an application reservation policy over the ALOHA MAC. The experiment C++ source lives under `plugin/` and is
compiled only into its standalone library; the NED declarations are under
`src/ardora/applications/observatoryviimac`. Wire framing differs across
profiles: R-MAC and UWAN pad to a 220-byte MTU; their control traffic, extra
ACKs and sleep behavior contribute to measured costs. This is a comparison
of these configured stacks rather than an isolated measurement of a single
algorithmic mechanism.

## Workloads and metrics

The stationary baseline places sensors at x = −38 m and +38 m, z = −50 m,
and the sink at the origin. Both send four readings 8 s apart, starting at
30 and 30.35 s. The start gives R-MAC time for setup. In immediate ALOHA,
the first two 412.5 ms DATA transmissions overlap at the equidistant sink by
62.5 ms; the baseline is therefore an intentionally contentious phase, not
an average over arrival phases. Variations change only the listed inputs:

* `load`: 12 offers per sensor at 1 s intervals;
* `burst`: eight offers per sensor at 0.1 s intervals, with simultaneous starts;
* `nearfar`: sensor x positions −10 and +75 m, retaining depth;
* `moving`: sensor B moves along +x at 0.1 m/s, starting at +38 m;
* `hidden`: sensors at x = −70 and +70 m at sink depth, with −60 dBm
  sensitivity. Isolated controls confirm that the sink receives the 70 m
  transmission while the other sensor does not receive at 140 m; reducing the
  threshold to −100 dBm restores the 140 m receipt. Radios can
  still detect energy at lower thresholds, so this establishes a decoding
  hidden-terminal geometry, not absence of energy sensing.

All profiles use 3,200 bit/s, 25 kHz, 2 kHz bandwidth, 1,500 m/s sound speed,
a 155 ms preamble, 1 µW modeled transmit power, synthetic path loss and
−96.2 dBmWpMHz background-noise spectral density, a 600 s horizon, no warmup,
and seed sets 0–2 by default. Motion changes positions; the medium samples
positions at transmission start for each frame. It does not model Doppler or
currents here. Initial geometry and offered readings match, but protocols
consume random draws differently, so matching seed numbers alone do not pair
channel outcomes.

`results.csv` reports unique sink deliveries and their offer-to-receipt delay,
including deliveries within the 30 s deadline; acknowledgments and their delay;
attempts, application retries, terminal failures, overflow and end-of-run queue;
duplicate receptions; each sender's delivery and acknowledgment counts; and
Jain's index for each pair of counts. A zero count for both senders leaves the
corresponding fairness undefined. Attempts and retries count the application
service; they do not count FAMA or R-MAC internal link retries. The receipt time is recorded when the sink
first receives each identity. The offer time is reconstructed from that source's
configured first offer, period and one-based sequence; this relies on the
scenario's periodic sources starting at simulation time zero. Deadline success
uses all offered readings as its denominator, including overflow and unresolved
items. Receipt-delay summaries include only unique receipts, so they omit
missing readings and should be read alongside delivery counts. The separate
acknowledgment deadline count is conservative: a reading
delivered on time whose ACK is late or lost is not counted there.

Radio joules integrate each data-radio and, for tone, each extra tone-radio
power vector over all three stations from time zero to 600 s. This includes
setup, sleep, listening and idle demand under the configured INET state-power
parameters: the data radio uses 0.1 W receive idle, 0.3 W busy, 0.2 W
receiving and 1 W transmitting; the INET defaults include 1 mW sleep and
2 mW transmitter idle. The extra tone radio uses 20 mW receive and 100 mW
transmit. It excludes CPU, battery conversion and mobility. Dividing by the
number of unique receipts is only meaningful for nonzero deliveries, and
setup/idle energy makes the horizon part of the metric. These synthetic settings
are not measurements of deployed modems.
