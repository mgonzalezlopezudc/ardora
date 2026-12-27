# Observatory VII access experiment: evidence and interpretation

The [reproduction guide](../../../../showcases/observatoryvii/mac/README.md)
describes the seven native-carrier profiles, their differences and all metrics.
The comparison is a small synthetic workload, not a deployment prediction or
protocol-conformance test. The delivered readings, delays, deadline counts,
retries, per-source fairness and integrated radio demand are reported per run
in `results.csv`. Undefined fairness and delay are empty, not zero.

## Design and verification

Each profile receives the same deterministic offered identities and times in
each scenario, including queue overflow. The setup, wire formats, control
airtime, sleep behavior and link-layer retry service differ by profile. Hence
an outcome describes a configured stack, including the additional reliable
application ACK. It does not isolate a protocol mechanism. The common 600 s
horizon includes setup and the drain period; unresolved queue entries are
retained in the accounting. The implementation checks for each run that
offered = acknowledged + failed + overflow + application queued, and that
acknowledgments do not exceed unique receipts. This identity does not assert
that every unacknowledged reading was lost: it may have arrived without its ACK.

The 30 s delivery deadline is measured from offer to first sink receipt for
each identity, with all offers in the denominator. The sink reconstructs the
offer from the configured periodic source and one-based identity; the scenario
starts both source modules at time zero. Application ACK deadlines and delays
are separate, conservative measures. Delivery fairness is Jain's index over
the two source delivery counts; no deliveries makes it undefined. Per-run
values are retained instead of pooling readings across runs. Three seed sets
are a sensitivity check, not an estimate of at-sea performance. Identical seed
numbers do not provide common random channel realizations across different
protocol event schedules.

The control suite independently suppresses the first received application ACK
for a single sender in six profiles and requires a duplicate, a retry, an eventual
ACK and a drained application queue. This is post-reception loss injection; it
does not model a calibrated bit error. It checks all 16 nominal TDMA radio
starts against the three assigned phases, and checks the first two receipt
delays against frame airtime plus independently calculated propagation. A
zero-offer TDMA control records no readings. Two
isolated ALOHA geometry controls verify a 70 m reading reaches the sink while
an otherwise identical 140 m reading does not reach the other sensor at the
selected sensitivity; relaxing sensitivity to −100 dBm restores the 140 m
receipt, checking the same destination and application path. With the configured
1 µW transmitter, 1 m reference,
1.5 spreading exponent and Thorp absorption, the centre-frequency received
powers are approximately −58.10 dBm at 70 m and −63.04 dBm at 140 m,
straddling the −60 dBm sensitivity. Those values do not include interference.
This is evidence for one decoding-hidden configuration;
it does not prove that the nodes cannot sense energy. R-MAC's separate existing
[reservation controls](../../../../showcases/rmac/README.md) exercise loss of
link grants, DATA and ACK, but are not a substitute for an exhaustive
seven-profile conformance audit.

The vector integrator includes all three data radios and, in tone mode, all
three extra tone radios. It uses piecewise-constant power from the first
recorded value through 600 s, including setup and idle time. These are selected
state powers, not measured modem energy, and no processor, mobility or battery
conversion demand is included. Matching the seed does not synchronize random
draws consumed by different protocols. No confidence interval or deployment
ranking follows from three repetitions.

The release runs used OMNeT++ 6.5.0 (build `ccd51e11a4`), INET 4.8.0
checkout `d32fbda99f` and ARDORA base `5867ae57` with local additions. The
loaded executable and libraries had SHA-256 values:

| Loaded image | SHA-256 |
|---|---|
| `opp_run_release` | `9097aa6ca404c2a1bd3724e07a62b0c1a31add921b5e327ee6ce36a041187c34` |
| `libINET.so` | `76cbf367743add7235d478be1ed9100823f858a4a85767fa0ca7defb03ca420b` |
| `libARDORA.so` | `5bc67e63f54f20ca2eead678d572e99b8cc531e37ec81a3fb867e526b2433a5b` |

The source checkout had other local changes. These binary hashes identify the
loaded images; the base commit alone does not establish their complete source
provenance. `manifest.json` identifies the experiment files compiled into the
standalone plugin and its build command. The first matching run configuration
and inherited sections were checked with `-q runconfig` and `-q sectioninheritance`.

The reading service now allocates its final frame size once and copies the
unchanged eight-byte header into it. The fresh GCC 15 release plugin build
produced no warnings; its empty build log is at
`/tmp/obvii-mac-clean/build.log`. These runs did not include a sanitizer build.

In addition to the scenario controls, the existing release fixture
`tests/protocol/acoustic/AcousticTdma.test` passed all six selected runs. It
uses release-active `PROTOCOL_CHECK` assertions for slot boundaries,
receiver overlap, delivery and oversize-drop behavior. The full fixture output
was saved at `/tmp/obvii-mac-clean-tdma-fixture.log` during this run.

## Observed comparison

All 126 release runs reached 600 s: seven profiles × six workloads × three
seed sets. The recording check found the required sink-receipt, sender-ACK and
radio-power vector identities in every run. After the frame-allocation change,
the fresh results CSV and every scalar and vector data record matched the
previous 126-run archive exactly. All 11 packet controls also passed and their
scalar and vector data records matched the earlier controls. The fresh run
artifacts are under `/tmp/obvii-mac-clean` and `/tmp/obvii-mac-clean-controls`.
The table shows the range across
seeds for unique receipts and receipts by 30 s; energy is the arithmetic mean
of three whole-horizon, three-station totals. The baseline offers eight
readings and the synchronized burst offers 16. The exact per-run values,
including per-sender fairness, delays, queue state and application retries,
are in [results.csv](results.csv).

| Profile | Baseline receipts / 8 | Baseline on time / 8 | Burst receipts / 16 | Burst on time / 16 | Baseline radio J |
|---|---:|---:|---:|---:|---:|
| ALOHA | 6 | 0 | 6–12 | 0 | 191.8 |
| Distance | 8 | 0 | 16 | 0 | 193.9 |
| Tone | 8 | 2–4 | 16 | 2–3 | 222.8 |
| FAMA | 8 | 2–4 | 16 | 1–2 | 203.5 |
| TDMA | 8 | 8 | 16 | 11 | 186.6 |
| R-MAC | 3–5 | 1 | 3–5 | 1 | 82.4 |
| UWAN | 8 | 8 | 16 | 6 | 394.9 |

For this deliberately aligned baseline, immediate ALOHA's initial DATA
intervals overlap at the sink. Its six receipts all arrived after the deadline.
In the near–far case it received all eight and four were on time in each seed;
that change also alters relative arrival times and signal strengths. The run
results alone do not identify which change caused the difference. TDMA
received all eight on time in each baseline, near–far, moving and hidden
configuration under its ideal slot and guard assumptions. Its burst still
missed five deadlines per seed despite all 16 eventual receipts.

The configured R-MAC run has lower total radio demand but also fewer receipts
and unfinished application queues. For example, baseline seed 0 delivered
five, acknowledged two, failed three and retained three in the application
queue at 600 s. Its 60 s application timeout can overlap the slower
link-layer reservation and acknowledgment process. The energy figure is
therefore not an energy-per-success comparison and does not establish that
R-MAC is preferable. UWAN's padded periodic transmissions and configured
power states contribute to its higher whole-horizon energy in this setup.
Neither observation establishes a ranking for real underwater modems.

The load case offers 24 readings per run. It includes a bounded eight-item
application queue per sensor, so application overflow and unfinished work
matter when interpreting delivery: compare the `overflow`, `failed`, `queued`
and `acknowledged` columns, not only delivered counts. Likewise, delivery and
ACK fairness can differ when a received reading is not acknowledged. These
short, three-seed runs are sensitivity examples, not estimates of a general
probability distribution.

The six final controls passed as described above, together with the TDMA,
zero-offer and three geometry checks. Release and debug baseline seed 0 rows
were identical for TDMA, R-MAC and UWAN, including both delay distributions'
summary values and integrated radio energy. The checks do not establish
release/debug parity for the other four profiles or for other seeds.

## A 900-second contact quota

A separate six-run packet-level check asks whether this same two-sensor link
can deliver **24 unique readings within 900 s**. Each sensor offers 12
readings at 60 s intervals; the first offers are at 30 and 30.35 s and the
last at 690 and 690.35 s. Thus there are nearly 210 s to drain after the
last offers. The deadline column below is the number received within 30 s of
its own offer, not the end of the contact. No extra quota is credited for
retries or duplicate receptions.

| Access | Seeds | Unique receipts / 24 | Within 30 s / 24 | Maximum receipt delay | Radio energy over 900 s |
|---|---:|---:|---:|---:|---:|
| Tone | 0–2 | 24 in every run | 24 in every run | 16.209–18.209 s | 343.705–343.708 J |
| Native TDMA | 0–2 | 24 in every run | 24 in every run | 2.104 s | 289.668 J in every run |

Both sources supplied 12 unique receipts in every run. Every reading was also
acknowledged, with no application retry, terminal failure, overflow, queued
reading or duplicate at 900 s. The [six individual rows](contact.csv) preserve
those counts. The quota was achieved for these six runs; this is not a
probabilistic guarantee. The link stays available throughout the 900 s and
uses the baseline stationary two-sensor geometry. There is no modeled vehicle
entry or exit, changing range, fleet contention, contact interruption, or
additional backhaul stage in this check. These results do not prove that the
full observatory can transfer 24 readings during every real contact.

Reproduce using the release plugin built by the comparison command above:

```sh
python3 showcases/observatoryvii/mac/contact.py \
  --library-dir /tmp/vii-mac-run --output /tmp/vii-mac-contact --jobs 3
```

Each contact run retains its exact command, log, scalars and vectors. All six
logs reached 900 s; scalar configurations confirmed the requested seed and
horizon, and all required receipt, acknowledgment and radio-power vector
identities were present. The repeated six-run contact CSV and all scalar and
vector data records matched the prior contact archive exactly; the fresh run
artifacts are under `/tmp/obvii-mac-clean-contact`. The same release simulator,
INET and ARDORA binaries
listed above were loaded, with the comparison's standalone plugin
SHA-256 `478d21aee91f5e91015110d4859fb35f81ccd87db830c64d81aa2b941d56c7ea`.
The contact driver used here has SHA-256
`7b502b207f83860de1ad61e0a3aab9b922338d6532ca0062a2c3327686f511d8`.
