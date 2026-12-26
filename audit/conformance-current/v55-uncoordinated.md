# V55 without advance terrestrial reservations

**Shared pair C at 3.125 W preserved every terrestrial delivery at all
four tested link settings.** All 96 satellite segments also arrived.
Their mean delay was 31.194 seconds, 16 seconds less than on exclusive
pair A. On the weakest link, reducing power from 6.25 W to 4.6875 W
recovered four of the 16 lost messages. At 3.125 W all 16 arrived.

**V55 remains partially covered.** The [live-grant review](v55-live.md)
established protection when an operator knows the terrestrial assignment.
Here two ships outside shore coverage choose their own default-map slots.
The satellite knows the footprint bounds and has no information about
their traffic. The six policies use existing settings. No scheduler
default has changed.

## What counts as protection

ITU-R M.2092-2 §A6-4 (printed pages 156–157) recommends the default
terrestrial bulletin map outside shore coverage and avoiding harmful
interference on shared channels. Section A1-2.1 gives a limit on power
flux density at a vertical dipole in 4 kHz. Neither clause supplies a
packet-loss allowance or a maximum interruption duration.

For this comparison a policy preserves service when it delivers every
message delivered in the matched control, without delaying access. This
is a deliberately strict experimental criterion. An observed loss does
not by itself settle the formal classification of harmful interference.
The probe separately checks the modeled shared-burst spectrum, power
and geometry. At 54.4° and 1,200 km, the estimated peak is below the
mask at every shared power. The margin increases from 0.080 dB at
12.5 W to 6.101 dB at 3.125 W. The delivery differences below show
why a positive margin alone cannot predict service on a weak link.

## Matched trials

[Fixture 405](../../tests/protocol/vdes/M20922VdesUncoordinatedSharing.test)
runs four link settings × eight access seeds × six policies. The trial
number is 48 × profile + 6 × (seed − 701) + policy. In the table below,
policy 0 disables satellite application data, policies 1–4 use shared
pair C in descending power order and policy 5 uses exclusive pair A.
Control signaling remains enabled. The power setting applies to the
satellite MAC. The two additional settings, one quarter of 12.5 W and
the midpoint between that value and 6.25 W, are sensitivity tests.

The terrestrial sender has its own random stream. It submits eight
17-byte messages at two-second intervals starting at 120, 180 and
240 seconds. Each payload identifies its submission. The sender's
−85 dBm detection setting exposes a hidden satellite transmitter.
The receiver uses −109 dBm. The low terrestrial powers bracket modeled
reception boundaries and do not represent a deployment survey.

The [probe](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h)
records actual transmissions and arrival intervals at the receiver.
The [checker](../../tests/protocol/vdes/check-uncoordinated-sharing.py)
requires eight distinct schedules per profile and identical terrestrial
slots and arrival intervals across each group of six policies. It
checks upper random-access positions against Figure 28 and matches
socket deliveries to the message ID and end of reception. It also
matches satellite burst and segment receipt times across shared powers,
including retries. The satellite sender must report success for the
matching request after receipt and within 59 seconds of submission.

## Terrestrial delivery

Each cell counts deliveries out of 192 submissions. At each shared power,
16 messages per profile overlapped a satellite burst at the receiver.
Exclusive operation produced 30 overlaps in time per profile, on separate
frequencies. The eight seeds repeat across profiles.

| Profile | Distance | Terrestrial power | Data off | C, 12.5 W | C, 6.25 W | C, 4.6875 W | C, 3.125 W | A, 12.5 W |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 1 km | 8 µW | 192 | 180 | 192 | 192 | 192 | 192 |
| 1 | 1 km | 16 µW | 192 | 192 | 192 | 192 | 192 | 192 |
| 2 | 10 km | 0.8 mW | 192 | 180 | 192 | 192 | 192 | 192 |
| 3 | 1 km | 4 µW | 192 | 176 | 176 | 180 | 192 | 192 |

In profiles 0 and 2 at full shared power, the four messages already
in reception when satellite energy arrived survived. All twelve that
started during the burst were lost. In profile 3 the same split occurred
at 4.6875 W. For example, in trial 153 (seed 702) the first
terrestrial message reached its receiver at 125.600003 s. The satellite
signal arrived at 125.602003 s. The message survived even though most
of its reception overlapped the burst. A second satellite transmission
at 144.798 s overlapped message 6, which was lost. Trial 154 repeated
the same transmissions at 3.125 W. Both messages arrived.

The longest loss streak was **one message** in every affected trial
group. Streaks are measured in transmission order within a run. The
spaced application traffic does not establish a bound for denser load.
The earlier [89-frame stress test](v55-live.md#independent-reassessment)
illustrates that limitation.

| Terrestrial outcome | Mean delay | 95th percentile |
|---|---:|---:|
| All 192 delivered | 11.153 s | 20.426 s |
| 180 delivered | 11.421 s | 20.426 s |
| 176 delivered | 11.564 s | 20.586 s |

Delay runs from submission to socket delivery. The nearest-rank
percentile and mean include delivered messages only. Matching slots
and arrival times show that the different means reflect which messages
survived. Losses have no assigned delay.

## Satellite cost

The satellite submits three 900-byte segments at 100, 160 and 220 s.
Each active policy delivers all 24 segments across eight seeds per
profile. The probe checks the endpoints, payloads and transfer times.

| Policy | Data bursts per profile | Mean segment delay | Delivered application rate |
|---|---:|---:|---:|
| Shared C, 12.5 W | 28 | 31.194 s | 120 bit/s |
| Shared C, 6.25 W | 28 | 31.194 s | 120 bit/s |
| Shared C, 4.6875 W | 28 | 31.194 s | 120 bit/s |
| Shared C, 3.125 W | 28 | 31.194 s | 120 bit/s |
| Exclusive A, 12.5 W | 48 | 47.194 s | 120 bit/s |

A shared burst can carry the whole segment. Four transfers per profile
needed a second burst. Exclusive operation uses two fragments for every
segment. The delivered rate divides 21,600 bits per run by a fixed
180-second window starting at 100 s. All five active policies keep up with
the offered load. This does not measure saturation capacity.

## Audit decision

Pair C at 3.125 W is a lower-delay option for the sampled links.
The test does not establish a safe power for unknown receivers or other
channel pairs. Even in this geometry, continuing to lower the power
can interrupt satellite service. A separate check repeated trial 148
(profile 3, seed 701) at 1.5625 W. Both builds failed the first delivery
check at 159 s. The release pilot recorded transmissions at 125.598
and 144.798 s. That single setting and seed do not identify the lowest
usable power.

The satellite has no information here about the terrestrial receiver's
margin. The selected power is fixed before the run. The test therefore
leaves automatic protection outside the sampled conditions unresolved.
Exclusive pair A remains the tested alternative when shared operation
cannot be justified from the available link information.

## Verification

On 26 December 2026 the expanded fixture and the three related sharing
fixtures passed in debug and release on a working tree based on
`e284bbbe`. The four fixtures covered 326 configurations per mode.
The [comparison ledger](expansion.csv) lists their names and run ranges.
The project, standards and manual checks passed.

The 192 configurations count as one native fixture. They extend the
original 128 cases by 64 matched runs. At each shared power the checker
requires four messages that start before the satellite burst and twelve
that start during it, per profile. It also checks for four retries across
the 24 transfers in each profile.

Both builds produced the same 10,268 V55 events. Restoring the previous
run numbers for the four original policies gave 6,792 events accepted
by the previous checker. The new checker rejected twelve altered copies
of each trace. Examples include restoring message 6 in trial 153,
removing it in trial 154 and delaying one satellite receipt by 1 µs
while leaving the burst times unchanged.

Two changes in private copies of trial 148 exposed different failures
in both debug and release. Reducing the configured and expected power
to 1.5625 W left the receiver without the first segment. Suppressing
the satellite application's completion callback at 3.125 W left the
receiver's segment intact, but the sender had no result for request 1.
Both checks failed at 159 s with distinct diagnostics.

To repeat the matrix, build both modes and run these commands from the
ARDORA root. The post-run command reads the probe events in `test.out`.

```bash
source ./setenv
fixture=tests/protocol/vdes/M20922VdesUncoordinatedSharing.test
MODE=release tests/run-test "$fixture" && MODE=debug tests/run-test "$fixture"
```

### Earlier 128-run comparison

The original matrix used OMNeT++ 6.5 and INET 4.8. The audit comparison
started at `b5562356`.

Debug and release produced identical sequences of 6,792 V55 observations.
In that review the runner retained a temporary copy of `test.out` before
cleanup. The checker produced identical summaries on both saved logs.

Seven edits to copies of each log were rejected. They removed a
transmission, a control delivery, a delivery already in reception, a
satellite retry, a satellite segment or a delivery at reduced power,
or duplicated a terrestrial receipt. The negative controls are separate
from the native replay.

| Selection | Debug | Release |
|---|---:|---:|
| Native fixtures, zero skips | 405/405 | 405/405 |
| Fixtures using the satellite helper, included above | 35/35 | 35/35 |
| Configurations across the five reviewed fixtures | 263/263 | 263/263 |
| Supplemental DTN cases | 19/19 | 19/19 |

The standards checks, manual build and inventory comparison passed.
The audit totals remain 170 covered, one partial, six outside scope
and one unresolved.
