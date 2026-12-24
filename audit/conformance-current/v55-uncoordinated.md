# V55 without advance terrestrial reservations

**Satellite-exclusive pair A preserved every terrestrial delivery in
these trials.** It increased mean satellite delivery time by 16 seconds
compared with shared pair C. Halving satellite power on C also preserved
delivery at three of the four link settings. At 1 km and 4 µW, every
overlapping terrestrial message was lost at both shared powers.

**V55 remains partially covered.** The [live-grant review](v55-live.md)
established protection when an operator knows the terrestrial assignment.
Here two ships outside shore coverage choose their own default-map slots.
The satellite knows the footprint bounds and has no information about
their traffic. The four policies use existing settings. No scheduler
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
and geometry. At 54.4° and 1,200 km, the estimated peak is 0.080 dB
below the mask at 12.5 W and 3.090 dB below at 6.25 W.

## Matched trials

[Fixture 405](../../tests/protocol/vdes/M20922VdesUncoordinatedSharing.test)
runs four link settings × eight access seeds × four policies. The trial
number is 32 × profile + 4 × (seed − 701) + policy. The satellite
sends either no application data, shared data at 12.5 W, shared data
at 6.25 W or exclusive data at 12.5 W. The power setting applies to
the satellite MAC. Control signaling remains enabled in every case.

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
slots and arrival intervals across each group of four policies. It
checks upper random-access positions against Figure 28 and matches
socket deliveries to the message ID and end of reception. It also
matches satellite data times across shared powers, including retries.

## Terrestrial delivery

Each cell counts deliveries out of 192 submissions. At each shared power,
16 messages per profile overlapped a satellite burst at the receiver.
Exclusive operation produced 30 overlaps in time per profile, on separate
frequencies. The eight seeds repeat across profiles.

| Profile | Distance | Terrestrial power | Data off | C, 12.5 W | C, 6.25 W | A, 12.5 W |
|---|---:|---:|---:|---:|---:|---:|
| 0 | 1 km | 8 µW | 192 | 180 | 192 | 192 |
| 1 | 1 km | 16 µW | 192 | 192 | 192 | 192 |
| 2 | 10 km | 0.8 mW | 192 | 180 | 192 | 192 |
| 3 | 1 km | 4 µW | 192 | 176 | 176 | 192 |

In profiles 0 and 2 at full shared power, the four messages already
in reception when satellite energy arrived survived. All twelve that
started during the burst were lost. For example, in trial 5 the first
terrestrial message reached its receiver at 125.600003 s. The satellite
signal arrived at 125.602003 s. The message survived even though most
of its reception overlapped the burst. A second satellite transmission
at 144.798 s overlapped message 6, which was lost.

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
| Exclusive A, 12.5 W | 48 | 47.194 s | 120 bit/s |

A shared burst can carry the whole segment. Four transfers per profile
needed a second burst. Exclusive operation uses two fragments for every
segment. The delivered rate divides 21,600 bits per run by a fixed
180-second window starting at 100 s. All three policies keep up with
the offered load. This does not measure saturation capacity.

## Audit decision

An independent test-only review found that an earlier checker would
accept dropping every overlapping message on both intermediate links.
The revised checker requires delivery when terrestrial reception
began first on those links. It also requires both overlap orders and
the same exposure at both shared powers. The reviewer rechecked those
changes. The checks throw exceptions in C++ or fail the Python command
in both modes.

The remaining gap has high impact and high confidence. At the weakest
setting both shared policies can lose every exposed message despite
the modeled flux margin. The experiment establishes a protective
choice for the sampled conditions. It does not show automatic protection
for unknown link budgets or other shared channel pairs. When continuity
at all four sampled settings is necessary and exclusive spectrum is
available, select pair A. Reduced power on C is a lower-delay option
where the assumed receiver margin is justified.

## Verification

The matrix uses OMNeT++ 6.5 and INET 4.8. The 128 configurations
count as one native fixture. The audit comparison starts at `b5562356`.

Debug and release produced identical sequences of 6,792 V55 observations.
To reproduce the table, run the fixture in each mode with the native
test runner. Its post-run command reads `test.out` and checks the matched
groups. The runner normally removes the working directory. For this
review the runner retained a temporary copy before cleanup. The checker
produced identical summaries when rerun on both saved logs.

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
