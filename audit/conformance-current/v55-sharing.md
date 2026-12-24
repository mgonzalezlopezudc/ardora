# Satellite resource selection and terrestrial reception

**V55 remains partially covered.** Configured exclusions restore both services
at the two tested ranges. Weak unreserved traffic can still be lost.

The [previous comparison](two-corrections.md#satellite-exclusive-downlink)
showed that moving a satellite transmission to pair A restored a lost
terrestrial message. It forced the pair in advance. This follow-up starts
at `90f06789` and tests whether the scheduler can make the choice from
a declared terrestrial reservation.

## What the satellite knows

ITU-R M.2092-2 §A6-4 gives terrestrial assignments priority within the
shore service area. It recommends avoiding terrestrial bulletin board
(TBB) resources and harmful interference. Ships outside shore coverage
use the default TBB. The satellite bulletin board (SBB) describes
satellite resources. Table 64 identifies pair A as satellite-exclusive
and pair C as shared.

The operator supplies recurring pair C downlink exclusions to the
satellite MAC. A window gives the first slot and a count within a
2,250-slot UTC minute. An interval crossing the minute boundary wraps
into the following minute. The default map is empty. The reservation
input represents prior coordination between operators. It conveys no
live knowledge of vessel queues or receivers.

For example, the following configuration protects the ship transmission
at minute slot 258 in runs 31 and 32.

```ini
*.satellite.satMac.terrestrialReservations = xml("<reservations><window first='258' count='1'/></reservations>")
```

The first shared candidate starts at nominal slot 210. The 2 ms transmit
advance puts its leading edge in slot 209. Its 2.392 s burst can reach
slot 300 at the model's 3,000 km propagation bound. Protecting a slot
from 209 through 300 therefore excludes this candidate. The scheduler
can select pair A and recalculate fragment capacity before the first
grant. After a grant it skips conflicting shared opportunities to preserve
fragment numbering.

## What the tests distinguish

[Fixture 332](../../tests/protocol/vdes/M20922VdesSharedMode28.test)
checks a 17-byte terrestrial message at both the transmitter and the
destination. A successful send alone would miss the loss. Except in the
deferral cases, the ship always transmits at absolute slot 4758. The
first satellite data burst starts at 125.598 s on either pair. The
receiver sees overlapping intervals even when frequency separation
protects the message.

| Runs | Condition | Expected observation |
|---|---|---|
| 16, 22 → 31, 32 | 1 km, 8 µW, reserve slot 258 | Both shore-controlled and default-map cases move from loss on C to delivery on A. |
| 29, 30 | Upper TBB on channel 2024 at 161.800 MHz | Slots 270, 276 and 282 block C in 29. The last fragment in 30 is at 192, so C remains available. |
| 33–36 | Reserve 208, 209, 300 or 301 individually | C, A, A, C. Either an early or a late boundary error changes a grant. |
| 37, 38 → 39, 40 | 10 km, 0.8 mW, reserve slot 258 | The same loss and recovery at the longer range. |
| 41–44 | 10 km, 0.8 mW, 65° and 80° | Both services deliver on shared resources at each elevation. |
| 45, 46 versus 50, 51 | 10 km, 1.6 mW, −105 versus −109 dBm | Both messages arrive at both receiver settings. This does not locate the failure threshold. |
| 47, 48 | 10 km, 12.5 W terrestrial power | Both services deliver on C. |
| 49 | 900 satellite bytes, slot 258 reserved | A first and final fragment on A reassemble as one segment. |

The default elevation is 54.4° and satellite power is 12.5 W in these
new runs. The low terrestrial powers expose sensitivity to interference.
They are experimental settings. The two distances use different weak
powers, so comparing them alone cannot isolate a distance effect.

### Independent checks on the announced resources

The [test helper](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h)
reads the channel numbers, bandwidths and all twelve length and function
fields from the transmitted SBB parts for pairs A and C. Expected bytes
come from Tables 67–68. The checks use fixed slot expectations from
Figures 52–53. They match ship, session, logical channel and link
in the grant to the on-air traffic. Runs 5, 8, 9 and 10 exercise the
uplink comparison. The operational runs check the downlink. The fixture
also counts all 16 shore fragments when controlled and requires both ships
to have the expected shore board or no active shore board at submission.

### Negative controls

In a temporary release fixture, moving the three overlapping reservations
in run 29 to slots 110–112 triggered the protected-slot check at 125.598 s.
Changing the first two announced pair C functions from 5, 5 to 0, 1
triggered the SBB check at 60.798 s. Invalid first slot 2250 and count
zero each stopped initialization. A window starting at 2249 with count
260 preserved run 31's fallback. Shortening it to 210 ended protection at
208 and the expected pair A check failed. These diagnostic edits are
separate from the regression totals.

## Why V55 remains partially covered

An independent reviewer used only the exported fixtures, helpers and
standard. The checks throw runtime errors in both modes. The reviewer
identified a counterexample that also survives inspection of the tests.
A satellite could honor every supplied reservation while ignoring a
newly announced terrestrial grant. Runs 12 and 14 check that the ship
withholds satellite delivery during a conflict. The satellite still
transmits. There is no terrestrial receiver checking the protected
transaction in those runs.

The [outside-coverage uplink](../../tests/protocol/vdes/M20922VdesTerSatelliteSharing.test)
checks terrestrial activity and satellite delivery. Terrestrial reception
at the intended peer and use of the correct default slot need separate
checks. The [89-frame experiment](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
shows why this matters. At 1 km and 8 µW the monitor loses all 89
co-channel frames at both 54.2° and 54.4°, even though the estimated
power flux density crosses the §A1-2.1 mask between the two angles.
Separated-band and terrestrial-only controls deliver all 89. The
estimate assumes an ideal spectrum and the stress cases deliberately
include emissions above the mask.

The next discriminating experiment would change a live shore grant
without updating the configured calendar. Check actual terrestrial
delivery against a satellite-silent control and require the satellite
to use a safe resource. Repeat outside coverage with an independently
calculated default slot. These experiments would test protection beyond
prior coordination. The standard leaves the coordination mechanism open.

## Verification

The full replay uses OMNeT++ 6.5 and INET 4.8. Each native fixture
runs separately through `tests/run-test` in debug and release. A pass
requires the named fixture, a successful aggregate and zero skips.
The 52 Mode 28 configurations count as one native fixture. The 19
supplemental cases per mode comprise eight TLS transfers, eight
independent-peer checks and three contact refusals.

| Selection | Debug | Release |
|---|---:|---:|
| Native fixtures, zero skips | 404/404 | 404/404 |
| Fixtures using the satellite helper, included above | 34/34 | 34/34 |
| Mode 28 configurations in fixture 332 | 52/52 | 52/52 |
| Supplemental DTN cases | 19/19 | 19/19 |

A passing fixture includes the expected losses described above. The
audit remains at 170 covered, one partial, six outside the selected
profile and one unresolved. The unresolved U01 comparison still needs
the licensed NMEA text.
