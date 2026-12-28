# Observatory VIII acoustic access evidence

The [experiment](../../../../showcases/observatoryviii/mac/README.md) compares
seven packet-level stacks under identical, simultaneous offers, rather than
claiming conformance to published protocols. The [historical matrix](historical/results.csv) contains one row
per configuration, with failures retained. An empty metric on a failed row is
not a recorded zero. The source-count array includes zeros and is ordered by
sensor index. The scenario measures first receipt, separately from application
ACK, and counts unfinished readings against the deadline denominator.

## Matched 6,000-second comparison

**TDMA and UWAN delivered the most readings on time at 64 sensors.**
Each cell gives unique first receipts within 300 seconds, followed by
all unique receipts by the end of the run. The column heading gives
the total offered. The [28 runs](results.csv) use the same two
synchronized offers per source, with one seed per configuration.

| Stack | 8 sensors, 16 offers | 16 sensors, 32 offers | 32 sensors, 64 offers | 64 sensors, 128 offers |
|---|---:|---:|---:|---:|
| ALOHA | 0 / 4 | 0 / 3 | 0 / 3 | 0 / 1 |
| Distance | 0 / 3 | 1 / 4 | 0 / 2 | 0 / 3 |
| Slotted FAMA | 2 / 7 | 0 / 5 | 0 / 2 | 1 / 3 |
| R-MAC | 2 / 5 | 0 / 1 | 0 / 0 | 0 / 0 |
| TDMA | 16 / 16 | 28 / 32 | 42 / 64 | 68 / 107 |
| Binary tone | 16 / 16 | 8 / 11 | 0 / 0 | 0 / 0 |
| UWAN | 16 / 16 | 25 / 32 | 37 / 62 | 66 / 93 |

All nodes had learned every peer before the first offer in both
[UWAN](readiness.csv) and [R-MAC](corrected-rmac.csv). Learning schedules
does not guarantee grants or timely delivery. The [ten fault and recovery
controls](controls.json) passed on the new timeline. The [receipt check](receipts.txt)
checked source parameters and timestamp differences for all 28 runs.
Zero deliveries leave no timestamps to test. These results describe
a synchronized burst and do not rank the stacks under other loads.

The [six-profile manifest](manifest.json) and [R-MAC manifest](corrected-manifest.json)
identify the same release library and plugin. The [join](../../../../showcases/observatoryviii/mac/combine.py)
checked hashes, timing and identities, then reread every schedule count
from the scalar files. The [original reducer](historical/matched-runner.py)
allowed missing schedule counts to default to zero. The current runner
requires them. The 1,800-second results below document the discovery
problem and are excluded from this table.

## Mechanism boundaries

* **T-Lohi-inspired:** the native model uses synchronized binary sensing and
  random backoff. Its energy detector cannot distinguish an arbitrary number
  of overlapping contenders. Orthogonal pilot counting is a different
  optional model and is not exercised by this matrix. See
  [detector qualification](../../../../doc/project/evidence/model/acoustic/t-lohi-design.md)
  and [Syed et al.](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf).
* **DACAP-inspired:** application messages provide RTS, CTS, WARNING, a
  range-dependent wait and retries over unslotted native ALOHA. The RTT
  calculation assumes fixed, unqueued control airtime and rejects a measured
  propagation value outside its bound. Conservative deferral and grant expiry
  are local choices; priority and full collision/timeout behavior are not
  implemented. See [VII](../../../../showcases/observatoryvii/mac/README.md)
  and [Peleato and Stojanovic](https://bpb-us-e1.wpmucdn.com/sites.northeastern.edu/dist/d/10834/files/2025/10/borja-commlet.pdf).
* **Slotted FAMA:** the native private RTS/CTS/DATA/ACK service uses ideal
  shared slot boundaries and bounded retries. The application adds a second
  ACK exchange. [Framing and timing qualification](../../../../doc/project/evidence/model/acoustic/slotted-fama-design.md)
  describes the framing and extensions.
* **R-MAC:** the native IPv4 MAC discovers neighbors and schedules, sleeps,
  requests reservations and retries. This experiment uses single-frame bursts
  and a setup and phase for each station. Setup and first-listen timing are
  necessary but do not prove that the sink learned every sender at offer time.
  End-of-run schedule counts are not a readiness snapshot. The independent
  [R-MAC checker](../../../../showcases/rmac/README.md) exercises lost grant,
  lost data, lost ACK, retry limits and conflicting reservations on a much
  smaller topology.
* **UWAN-MAC:** the VII-derived experiment-only IPv4 adapter learns advertised
  schedules, wakes around predicted receptions, and sends periodic padded
  frames. Payloads are MAC broadcast and IPv4 filtered, and there is no link
  DATA ACK. A missed advertised cycle can cause HELLO solicitation and expiry;
  the number of schedules at the end cannot establish initial readiness.
  See the [underwater schedule-learning description](../../../../showcases/oceanmac/README.md).

The included checks are finite examples. They do not establish original
algorithm completeness, stability under all adverse schedules, or deployment
performance.

## Original 28-run comparison

All 28 release simulations reached 1800 s and passed the recorder and
accounting checks. The archived [results](historical/results.csv) retain each row and
its per-sensor counts. The table shows first deliveries within 300 s, followed
by all first deliveries. The respective offered totals are 16, 32, 64 and
128. A timely delivery does not require the ACK to return on time.

| Access | 8 sensors | 16 sensors | 32 sensors | 64 sensors |
|---|---:|---:|---:|---:|
| ALOHA | 0 / 4 | 0 / 3 | 0 / 3 | 0 / 1 |
| Distance | 0 / 3 | 1 / 4 | 0 / 2 | 0 / 3 |
| Binary tone | 16 / 16 | 8 / 11 | 0 / 0 | 0 / 0 |
| Slotted FAMA | 2 / 7 | 0 / 5 | 0 / 2 | 1 / 3 |
| TDMA | 16 / 16 | 28 / 32 | 42 / 64 | 69 / 109 |
| R-MAC, pre-fix | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| UWAN | 16 / 16 | 24 / 32 | 36 / 62 | 66 / 97 |

These are one-seed outcomes under synchronized offers. For example, with 64
sensors the TDMA sink received 109 readings but only 14 were acknowledged;
53 had reached the application's retry limit and 61 remained queued. Receipt
and acknowledgment are therefore distinct outcomes, not competing counts of
lost packets. Tone delivered 11 of 32 at 16 sensors, but no sender received an
application ACK by the horizon. Energy includes the entire startup and idle
window: the pre-fix R-MAC's low energy accompanies zero deliveries and does
not establish an energy efficiency advantage. Different control traffic,
frame sizes, sleep policies and setup also prevent isolating the MAC algorithm.

The original R-MAC slot was too short. Its two seconds must accommodate a
200 ms propagation allowance and up to nine 320 ms controls at eight sensors;
320 ms includes the 155 ms preamble, 30 ms radio header and 135 ms MAC frame.
The original library accepted that setup because its IPv4 startup could enter
the setup before initializing the control-frame timing. Its zero-delivery rows
are retained as evidence of that misconfiguration, not a valid R-MAC
performance comparison. In a separate pre-fix eight-sensor replay with 4 s
setup slots, every station retained eight schedules just before offers; it
received 5/16 readings by the full horizon. This does not repair the original
rows. The [positive-control scalars](rmac-positive.csv) and the independent
[ten-case R-MAC controls](rmac-controls.json) are retained separately.

The run loaded prebuilt release binaries from the ARDORA and INET
installations under OMNeT++ 6.5.0. Their exact SHA-256 values and the plugin's
source hashes are in the [historical manifest](historical/manifest.json). The ARDORA checkout was
at base revision `a9c8a80a` with unrelated local changes; the base revision by
itself does not prove complete binary provenance. Full commands, logs, scalar
and vector data are in `/var/tmp/ard8-access-main2`, and the positive-control
trace is in `/var/tmp/ard8-access-rmac-positive` on the run host.

The [native fixture log](native-fixtures.log) records passing debug selections
of `TLohi.test`, `SlottedFama.test` and `SlottedFamaRetry.test`. The fixtures'
assertions and timing oracles apply to their own selected small topologies;
they do not establish the scaled comparison or release-mode assertion coverage.
The independent R-MAC release checker passed its ten documented cases.

The [historical readiness replays](historical/readiness.csv) stop one
nanosecond before the first offer. The R-MAC sink had no learned schedules at
any size. UWAN's sink and every source retained all peer schedules at every
size. These counters establish that schedules were present at that instant,
not that the links would remain reliable afterwards.

The [historical packet controls](historical/controls.json) passed six
single-sender lost-application-ACK cases, a lost CTS and WARNING recovery for
Distance, a tone contention trace, and a UWAN missing-cycle comparison. In the
tone control, 60 of 76 rounds reported busy and selected a backoff; all
reported contender counts were zero, as expected for the binary model. In
the UWAN control the sink recorded one missed cycle versus zero in the paired
normal run. These checks cover selected injected events, not all failure
orders. Two earlier control batches are also retained: a wildcard assignment
mistakenly disabled all offers in the intended single-sender controls, so
those checks failed without exercising the failure paths. Replacing it with
explicit per-sensor offer counts produced the passing batch.

## Corrected R-MAC on the matched 6000 s timeline

The corrected IPv4 initialization waits until the physical control duration is
known before scheduling discovery. Each station then has a setup slot large
enough for all replies and the propagation allowance. For 8, 16, 32 and 64
sensors the slots are 4, 6, 11 and 22 s; all stations retained all peer
schedules one nanosecond before the first offer. The corrected library rejected
the deliberately undersized 2 s slot. The [corrected R-MAC rows](corrected-rmac.csv)
and [binary manifest](corrected-manifest.json) retain those checks and the
full runs. The offers are 4750 and 4810 s, and the horizon is 6000 s for every
size. Corrected R-MAC energy is integrated over this longer interval; do not
compare it directly with the historical 1800 s energy totals.

| Sensors | First receipts by 300 s / all receipts | Offers | All stations learned all peers before offers |
|---:|---:|---:|:---:|
| 8 | 2 / 5 | 16 | yes |
| 16 | 0 / 1 | 32 | yes |
| 32 | 0 / 0 | 64 | yes |
| 64 | 0 / 0 | 128 | yes |

For the 64-sensor corrected run the sink recorded no grants, so its successful
setup did not lead to delivery under these simultaneous offers. This observation
alone does not identify a unique cause of the missing grants. The independent
receipt check matched each of the five eight-sensor and the one 16-sensor
receipt timestamps and delays to the configured offer times. The 32- and
64-sensor checks were vacuous because no receipts were recorded. The sink
service validates the source and sequence before reconstructing its offer time;
the external check has no independent sequence field.
