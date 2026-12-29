# Receiver-assisted VDE downlink sharing

**Receiver feedback preserved all 1,152 terrestrial messages and cut
mean satellite delay by 6.933 seconds compared with exclusive operation.**
Keeping the 3.125 W satellite downlink on shared pair C was faster still,
but cost 32 terrestrial messages. All three active policies delivered all
144 satellite segments. These are matched simulations with an ideal
feedback link and a receiver threshold chosen using the
[earlier V55 results](../baseline/v55.md).

| Downlink policy | Terrestrial deliveries | Shared segments | Data bursts | Mean satellite delay |
|---|---:|---:|---:|---:|
| Satellite data off | 1,152 / 1,152 | 0 | 0 | — |
| Pair C with a 3.125 W ceiling | 1,120 / 1,152 | 144 | 168 | 31.194 s |
| Forced exclusive pair A | 1,152 / 1,152 | 0 | 288 | 47.194 s |
| Receiver feedback and the same ceiling | 1,152 / 1,152 | 64 | 236 | 40.261 s |

A satellite must choose the band before it fragments a segment. A power
ceiling alone leaves it blind to the strength of the signal at the ship
trying to receive a terrestrial message. In the fixed-policy trials,
a 3.125 W satellite downlink preserved every overlapping message sent at
4 µW from 1 km away. Reducing the terrestrial transmitter to 3 µW erased
every overlap.

## What the satellite learns

The optional [MAC policy](../../src/ardora/linklayer/vdes/sat/VdeSatMac.cc)
uses an ideal feedback link from a list of upper-band terrestrial radios.
When a radio finishes attempting a reception, it reports the modeled desired
signal power and whether the terrestrial frame decoded. Using total power
instead could mistake interference from the satellite for a stronger
terrestrial signal. Reports arrive instantaneously and consume no airtime.
The satellite sees neither the trial identity nor future transmission times.

Each radio must have at least one successful reception at or above the
operator's signal floor within the report lifetime. A report of a weak
or failed reception vetoes sharing for that same interval, even if a
strong packet follows. A report expires at exactly the configured age,
so a silent receiver cannot authorize reuse indefinitely.

Only completed attempts emit the radio's `receptionEnded` signal. When a
local transmitter impairs reception aboard the same ship, the
[co-site radio](../../src/ardora/physicallayer/wireless/vdes/VdesCoSiteRadio.cc)
can abort it and emit `coSiteDrop` instead. Neither an aborted reception
nor a packet the radio never attempted supplies a report. A previous
strong report can still authorize sharing until it expires.

The three-vessel fixture enables sharing at both ends of the satellite
link. Its satellite monitors the receiving ship's 100 kHz upper data
radio on 161.8375 MHz. These settings reproduce the adaptive policy.

```ini
*.satellite.satMac.preferSharedDownlink = true
*.satellite.satMac.transmitPower = 3.125W
*.satellite.satMac.adaptiveSharedDownlink = true
*.satellite.satMac.sharedDownlinkPowerLimit = 3.125W
*.satellite.satMac.monitoredTerrestrialRadios = "^.^.vessel[2].terRadio.receiver[3]"
*.satellite.satMac.minimumTerrestrialSignalPower = 1.2e-13W
*.satellite.satMac.terrestrialReportLifetime = 60s
```

Adaptation is off by default. When enabled it always requires a positive
power ceiling. An absent ceiling, floor, lifetime or monitor list leaves
the satellite on exclusive pair A. Existing map, flux, preference and
terrestrial reservation checks retain precedence. List additional radio
paths separated by spaces to require agreement from every monitor.

[Session setup](../../src/ardora/linklayer/vdes/sat/VdeSatDataAccess.cc)
selects Link 25 on pair A or Link 28 on shared pair C. The first allocation
remains tentative until the satellite sends it on the announcement
signalling channel (ASC). If the [scheduler](../../src/ardora/linklayer/vdes/sat/VdeSatShortAccess.cc)
finds that permission has lapsed at that instant, it replaces the tentative
resource and recomputes fragmentation for pair A. Once the satellite
advertises a shared grant, changing the band would invalidate the
receiver's fragment expectations. If permission lapses before a burst
or a required retry, the
[session](../../src/ardora/linklayer/vdes/sat/VdeSatDataSession.cc)
reports `VDE_INTERRUPTED`. The next request can choose a fresh band.
Transmit power, uplink selection and bulletin transmission are unchanged.

## How to interpret the experiment

[ITU-R M.2092-2](../../doc/project/evidence/protocol/vdes/standards.md),
Annex 6 §4, PDF pp. 158–159, distinguishes exclusive and shared satellite
resources, gives terrestrial assignments priority and calls for avoiding
harmful interference outside shore coverage too. The feedback link,
decision rule and all thresholds are research choices. The 60 s lifetime
spans one traffic cycle. We chose the 120 fW floor between the modeled
signals for 3 and 4 µW in the original V55 geometry, deliberately using
the known transition to test the mechanism. This replay cannot establish
a general safe margin or field performance. **V55 remains partial.**

Each [trial](../../tests/protocol/vdes/VdeSatAdaptiveSharing.test) uses
the same hidden terrestrial sender, 24 unacknowledged 17-byte messages
and, when satellite data is enabled, three 900-byte satellite segments
submitted at 100, 160 and 220 s. The terrestrial sender has a separate
random stream. For each of six link profiles and eight seeds (701–708),
the [checker](../../tests/protocol/vdes/check-adaptive-sharing.py)
matches the selected slots, arrival intervals and delivered message
identities. It compares each satellite transfer with its fixed-band
counterpart, including retries, and checks receive power against a
free-space path to the dipole. All active cases use 3.125 W, including
the exclusive control. This holds power fixed across bands.

## Where sharing helped

The first satellite segment arrives at the MAC at 100 s, before the
terrestrial workload begins. Without a report, the adaptive policy
uses pair A. By the next decision at 160 s, the radio has heard
terrestrial traffic. The table shows the measured signal at that radio
and the band selected for each of the three segments. Each row covers eight
access seeds, 192 terrestrial messages and 24 satellite segments.

| Profile | Range | Transmitter | Received | Fixed C deliveries | Adaptive deliveries | Adaptive bands | Mean adaptive delay |
|---|---:|---:|---:|---:|---:|---|---:|
| 0 | 1 km | 8 µW | 260.8 fW | 192 | 192 | A, C, C | 36.794 s |
| 1 | 1 km | 16 µW | 521.5 fW | 192 | 192 | A, C, C | 36.794 s |
| 2 | 10 km | 800 µW | 260.8 fW | 192 | 192 | A, C, C | 36.794 s |
| 3 | 1 km | 4 µW | 130.4 fW | 192 | 192 | A, C, C | 36.794 s |
| 4 | 1 km | 3 µW | 97.8 fW | 176 | 192 | A, A, A | 47.194 s |
| 5 | 1 km | 2 µW | 65.2 fW | 176 | 192 | A, A, A | 47.194 s |

On each weak link, all 16 messages overlapping fixed pair C were lost.
Four had already begun arriving when the satellite signal reached the
ship. The checker counts those in its `leading` column. In contrast,
adaptation permitted 11 overlaps in each of the four stronger profiles,
including three already in progress, without losing a terrestrial message.

For example, message 9 in trial 163 reached its receiver in slot 6984
at 186.240003 s. The receiver delivered it at 186.265837 s. Trial 164
repeated the same access schedule with a floor of just 50 fW. The
satellite chose C and its burst arrived from 185.602003 to 187.994003 s.
The terrestrial message was lost, prompting the satellite to use A for
the final segment. That reaction came too late to recover message 9.

The equal weighting of these profiles describes the test matrix. It
does not estimate how frequently the six link conditions occur at sea.
When receiver coverage or calibration is uncertain, forced pair A
remains the conservative option for this workload.

## Controls that can change the decision

The fifth policy in each group is a separate challenge. Its settings
vary by profile and do not enter the main comparison.

* **Expired reports, profile 0.** Seven seeds use a 1 ms lifetime and
  stay on A. In trial 4 the lifetime is 31 s. The satellite advertises
  Link 28 at 182.398 s, but the latest report expires at 184.305837 s.
  At 185.598 s the satellite interrupts the request without transmitting.
  At the next grant, the most recent report is already stale, so the
  satellite announces A and delivers the third segment in two fragments.
* **Missing agreement, profiles 1 and 2.** A silent second radio in
  profile 1 prevents reuse despite the strong first receiver. In
  profile 2 a ceiling of 3 W rules out sharing at 3.125 W.
* **Temporary weakness, profile 3.** A reduction to 3 µW from 119 to
  130 s is followed by strong receptions before 160 s. The weak samples
  still rule out C for the second segment. The third uses C after the
  veto expires.
* **Overly permissive floor, profiles 4 and 5.** At 50 fW, the two
  weakest links together lost 16 of 384 messages. Four of 48 satellite
  requests also ended in interruption because a failed terrestrial
  reception vetoed a needed retry. The other 44 segments averaged
  41.085 s. Averaging only completions would hide those interruptions.

### What happens between queueing and sending a grant?

Three additional trials follow the 240-run comparison and stay out of its
averages. Trials 240 and 241 repeat seed 701 on profile 0. The last report
arrives at 153.305836668974 s, so it is 29.092163331026 s old at the
182.398 s ASC opportunity. In trial 240 the report expires at exactly that
instant. The satellite sends a Link 25 grant and delivers both fragments
on A. Extending the lifetime by one picosecond in trial 241 permits a
Link 28 grant on C, but permission has expired by the scheduled burst
at 185.598 s. The satellite interrupts the transfer without starting RF.

Trial 242 repeats seed 706 on profile 0. The first shared burst needs a
retry. After the satellite queues its next grant, a temporary reduction
in terrestrial transmitter power produces a weak report at 198.265837 s.
The satellite cancels the queued retry and interrupts the transfer at the
201.598 s ASC opportunity. Without the final permission check, the
satellite advertised Link 28 at 201.598 s and discovered the veto only at
204.798 s. The checker verifies the grants and the interruption times
separately, so suppressing the burst alone cannot pass this case.

## Reproduce the comparison

With OMNeT++ 6.5.0, INET 4.8.0 and both ARDORA build modes available,
run the following from the repository root. The optional trace path
must be fresh and absolute because the runner removes its work directory.

```bash
source setenv
work=$(mktemp -d)
for mode in release debug; do
    MODE=$mode ARDORA_COEXISTENCE_TRACE="$work/$mode.events" \
        tests/run-test tests/protocol/vdes/VdeSatAdaptiveSharing.test || exit 1
    python3 tests/protocol/vdes/check-adaptive-sharing.py "$work/$mode.events" || exit 1
done
cmp "$work/release.events" "$work/debug.events"
```

For trials 0–239 the trial number is `40 × profile + 5 × (seed − 701) + policy`, with
indices 0 through 4 for data off, fixed C, forced A, adaptive and the
profile-specific challenge. The checker measures delay from
submission to first application receipt, including retries. The probe
checks sender confirmation separately.

In a separate debug check of trial 4, we varied the report lifetime
around the exact age of the latest report at the scheduled burst.
Lifetimes of 32.292163331025 and 32.292163331026 s blocked transmission.
Adding one more picosecond allowed the burst at 185.598 s. Separate
overrides in trial 3 forced pair A with a missing monitor list, zero
floor, zero ceiling, zero lifetime, disabled preference, a failing flux
check or a reservation covering slot 258. Negative thresholds and
duplicate radio paths failed at initialization.

Both debug and release builds passed all 243 trials. The 14,141 event
lines matched byte for byte with
SHA-256 `1529b013f8fc8bde1eea1f1f1e3376718f36455ee5ef267a3882d660d33d2e07`.
The original implementation failed the checker on trials 4 and 240–242
when replayed without the ASC permission check. Adding the check left
the other 239 original event sequences unchanged.

The checker rejected nine independent changes to the recorded events,
including a false terrestrial delivery, a missing interruption, a burst
after permission expired and a satellite arrival shifted by 1 ns.
