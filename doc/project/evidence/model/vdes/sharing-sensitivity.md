# V55 sharing sensitivity at matched receiver arrival times

**A 1.25 dB reduction in terrestrial transmit power changed the outcome
for all 16 overlapping messages.** At 1 km and 3.125 W shared satellite
power, the receiver delivered all 192 terrestrial messages at 4 µW.
At 3 µW it lost those 16 and delivered the other 176 at exactly their
control times. The loss affected every access seed. When preserving
every terrestrial delivery matters and the receiver margin is unknown,
the [campaign's exclusive pair A](campaign.md#v55-service-outcome)
remains the safer choice for this workload.

## How long did the signals overlap?

The [fixture](../../../../../tests/protocol/vdes/M20922VdesUncoordinatedSharing.test)
places a satellite 1,200 km away at 54.4° elevation. A hidden terrestrial
sender uses a sensing threshold of −85 dBm while the receiving vessel
uses −109 dBm sensitivity. Both terrestrial short data and shared
satellite Link 28 occupy 100 kHz at 161.8375 MHz. No shore station
coordinates access. The control disables satellite data while keeping
control traffic active.

For each of eight seeds, the [probe](../../../../../tests/protocol/vdes/VdeSatBulletinTestSupport.h)
records 24 terrestrial transmissions and the arrival intervals of both
signals at the same receiver. Matching by seed and payload identifier
allows a direct check of slots and arrival times against the control.
Overlap is the earlier end minus the later start, counting only
positive durations. Across the 1 km profiles, the terrestrial
intervals matched exactly. For a given seed the shared satellite bursts
and segment receipts also matched across the four shared powers.

Four packets had already arrived at the receiver about 2 ms before
the interference began. Their final 23.834 ms overlapped the burst.
Another twelve spent the entire 25.833 ms under interference. The
table gives **losses by group**. For example, (0, 12) means all four
packets already in progress survived while all twelve fully exposed
packets were lost.
Each cell covers the same eight schedules. All 176 messages outside
the bursts arrived in every cell.

| Terrestrial power at 1 km | Shared 12.5 W | Shared 6.25 W | Shared 4.6875 W | Shared 3.125 W |
|---|---:|---:|---:|---:|
| 16 µW | (0, 0) | (0, 0) | (0, 0) | (0, 0) |
| 8 µW | (0, 12) | (0, 0) | (0, 0) | (0, 0) |
| 4 µW | (4, 12) | (4, 12) | (0, 12) | (0, 0) |
| 3 µW | (4, 12) | (4, 12) | (4, 12) | (4, 12) |
| 2 µW | (4, 12) | (4, 12) | (4, 12) | (4, 12) |

At 4 µW, reducing satellite power from 6.25 to 4.6875 W recovered
only the four packets already in progress. Reducing it again to
3.125 W recovered the other twelve. The early packets also had
shorter exposure, so this comparison cannot separate acquisition
timing from overlap duration. The [receiver](../../../../../src/ardora/physicallayer/wireless/vdes/VdesReceiver.cc)
treats Link 28 as interference on the terrestrial data band.
The 1.25 dB step is calculated as 10 log₁₀(4/3) at fixed geometry.
The logs contain no measured receiver margin. These samples bracket
a change in delivery without locating a universal power threshold.

## Why did the reported mean delay increase?

At 3 µW and 3.125 W, the loss counts for seeds 701 through 708 were
1, 3, 1, 2, 2, 2, 2 and 3. The missing messages were relatively fast
in the data-off control. To see the effect, subtract each submission
time from its application receipt time and group the control by
whether the same message survived sharing.

| Terrestrial messages | Count | Mean control delay | Mean shared delay |
|---|---:|---:|---:|
| Received in both cases | 176 | 11.5636 s | 11.5636 s |
| Received only in the control | 16 | 6.6308 s | No receipt |
| All delivered in each case | 192 control, 176 shared | 11.1525 s | 11.5636 s |

The apparent 0.4111 s increase comes entirely from which messages
remain in the average. Comparing paired receipts gives zero change
for each surviving message. The same loss identities recur at 2 µW.
For comparison, exclusive pair A delivered all 192 at 3 µW despite
30 terrestrial arrivals overlapping its data bursts in time on a
different frequency.

## Satellite delay at the offered load

Each active trial offers three 900-byte satellite segments at 100,
160 and 220 s. Across eight seeds per profile, 20 of 24 shared
segments arrived after 27.9940 s. Four needed a second burst and
arrived after 47.1940 s. All 24 exclusive segments required two
fragments and arrived after 47.1939 s. Thus the mean saving of
16.0 s on pair C came almost entirely from the 20 single-burst
transfers. The slowest observed shared transfers took essentially
the same time as exclusive transfers.

Both policies delivered 120 bit/s of application data over the
180 s offered-load window per trial. Because every active trial
uses the same arrival rate and payload size, the records cannot
establish saturation throughput. A load study would need increasing
arrival rates, queue growth and unfinished transfers at a common
cutoff. Different geometries, receiver calibration and independent
traffic patterns also remain open for the harmful-interference
question in M.2092-2 Annex 6 §4 (V6-042).

## Reproducing the comparison

This reanalysis used the saved debug and release streams from the
[six-profile baseline](../../../../../audit/baseline/v55.md#reproduction-and-verification).
Each passed the [existing checker](../../../../../tests/protocol/vdes/check-uncoordinated-sharing.py).
Both streams of 23,364 lines beginning with `V55 ` had SHA-256
`cbfa74e3f7d2634252b3c761ccf6c347d2d5ed770e81a802f7400c5a11719839`.
The two builds provide one set of observations. No additional
simulation was run.

For an independent count, group the events by trial number
`72 × profile + 9 × (seed − 701) + policy`. Profiles 0 through 5
use 8, 16, 800, 4, 3 and 2 µW respectively. Profile 2 uses 10 km
and is excluded from the fixed-distance table. Policies 0 through 5
select data off, the four shared powers in table order and exclusive A.
Policies 6 through 8 repeat the guarded choices and supply no extra
seeds. Join each `tx` to its `rx` by identifier within the trial and
compare its arrival interval with each `sat` interval. For message
number `i` starting at 1, the submission time in seconds is
`120 + 60 × floor((i − 1) / 8) + 2 × ((i − 1) mod 8)`.
Use the `segment` period index starting at zero to subtract
`100 + 60 × period` from each satellite receipt.
