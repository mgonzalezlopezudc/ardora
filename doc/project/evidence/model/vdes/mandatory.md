# Mandatory VDES checks by operating condition

The first set of 63 mandatory decisions covers 11 common link requirements
and 52 terrestrial VDE requirements from [ITU-R M.2092-2](../../protocol/vdes/standards.md).
In that initial review, 46 had verified observations in the stated conditions and 17
had partial evidence. The [observation ledger](../../../audit/campaign/observations.csv)
records each comparison by decision ID and distinguishes a boundary
test from an end-to-end exchange.

## From received power to a channel recommendation

When three fragments share an acknowledgment, averaging the received power
ratios before conversion can produce a different answer from averaging the
three channel quality indicators (CQIs). Annex 2 §1.2.8 specifies the latter.
The receiver converts a symbol signal-to-interference-plus-noise ratio
(SINR) in decibels to a CQI by adding 40 to four times the SINR and limiting
the result to the range 0–255.

| Symbol SINR in dB | Expected CQI in the acknowledgment |
|---|---|
| −10.25, −10, −9.75 and −9.5 in separate exchanges | 0, 0, 1 and 2 |
| 53.5, 53.75 and 54 in separate exchanges | 254, 255 and 255 |
| 10.25 for each fragment | 81 |
| 0, 5 and 25 for three fragments in one exchange | 80, the mean of 40, 60 and 140 |

The [CQI fixture](../../../../../tests/protocol/vdes/M20922VdeTerCqi.test)
controls the three linear indications after decoding, allowing even a
below-threshold value to reach the estimator. This isolates conversion and
averaging from packet loss. A separate [mode transition test](../../../../../tests/protocol/vdes/M20922VdeTerModeTransition.test)
follows a recommendation through the grant and the next data transmission.
A missing fragment delays the change. The profile's switching threshold
is a model choice. These tests do not establish receiver sensitivity.

## Access and packing

Two ASM submissions moved from one simulation tick before a slot boundary
to one tick after it. In runs 3 and 4 of the [delivery test](../../../../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test)
the corresponding departures moved from slots 2288 and 2625 to 2289 and
2626. The test also checks the encapsulated AIS Message 8 identifiers and
data bits against the input and the receiving socket. A separate
[clock check](../../../../../tests/unit/VdesSlotClock_1.test) reconstructs
slot times from 2,250 slots per minute at two epochs and checks the adjacent
ticks. V2E-013 remains partial because these clock checks do not compare
an AIS station and a VDES station under clock drift.

The [mode selector test](../../../../../tests/protocol/vdes/M20922VdeTerReservedModes.test)
checks all four reserved communication identifiers, 35–38. Positive controls
with Link IDs 11, 17 and 19 distinguish rejection of the reserved values
from failure of the selector as a whole. It exercises local selection only.

## Terrestrial VDE transfers

This review applies the February 2026 edition of ITU-R M.2092-2 to terrestrial
ship, shore and peer stations. The source register uses one-based PDF pages. The
reviewed provisions cover the CRC in §4.10, random access in §§4.21–4.22 and 4.27,
allocation and assigned slots in §4.23, the service procedures in
§§4.28.1–4.28.10, and the message fields and unsigned segments in §§4.9 and 4.29.
The observation table names the station role and condition for each verdict.

Independent information-block vectors check the terrestrial CRC on Link IDs 11, 17
and 19 and the reserved priority byte in Message 0 across four selection intervals
and four system statuses. The packet format checks also exercise unsigned start,
continuation and end fragment types at one-, two- and three-fragment capacity
boundaries.

In controlled simplex operation, the checks correlate radio departures and payload
delivery with decoded assignments and separately derived slot positions. The
malformed zero-delay grant reaches the ship radio with its CRC intact. Data must
wait through fresh access and a valid grant. Delays of one, two and four frames
exercise the authorization boundary. A completed transmission and its reply use
the grant's data and data-signaling opportunities. The selectivity checks induce
middle or final fragment loss and compare the positions lost with the bits in the
negative acknowledgment.

The random access channel (RAC) exhaustion test pairs four consecutive blocked
choices with recovery when blockers stop before the final choice. The tier test
can distinguish sufficient free slots from seven free slots plus a fallback. Testing the order of several fallback tiers within a single candidate set
requires a separate comparison.
The test following a control-station interval extension checks the last newly
eligible slot but does not measure a fully empty extended interval. The local
equipment priority checks include actual AIS/ASM RF, although only the paired AIS
run demonstrates preemption of an already selected VDE opportunity.

Controlled and autonomous broadcasts run in separate fixtures. For the autonomous
compound burst, the helper identifies Message 90 and checks two constituents, then
ties data to an observed grant. It does not identify the second constituent
independently. The controlled ship-broadcast helper checks the mobile Message 90
on RAC and ties data to the grant but does not independently establish use of the
announcement signaling channel (ASC) for that grant. The autonomous peer exchange
and shore-relayed exchange cover different control-station conditions. For
ship-to-shore Message 92, the observation follows the campaign's stated
interpretation that §4.22 governs mobile RAC access.

## Reproduction

The 25 fixtures select 255 runs per mode with OMNeT++ 6.5.0 and INET 4.8.0.
From the repository root in the active simulation environment, use Bash
with matching release and debug libraries. The [campaign guide](../../../audit/campaign/README.md)
explains how to reproduce the full register.

```bash
fixtures=(
    tests/protocol/vdes/M20922AsmBroadcastDelivery.test
    tests/protocol/vdes/M20922VdeTerAutonomousBroadcast.test
    tests/protocol/vdes/M20922VdeTerAutonomousFreeLanes.test
    tests/protocol/vdes/M20922VdeTerAutonomousShortData.test
    tests/protocol/vdes/M20922VdeTerContinuation.test
    tests/protocol/vdes/M20922VdeTerControlledShipToShip.test
    tests/protocol/vdes/M20922VdeTerControlledShortDirections.test
    tests/protocol/vdes/M20922VdeTerCqi.test
    tests/protocol/vdes/M20922VdeTerFragmentLoss.test
    tests/protocol/vdes/M20922VdeTerFragmentation.test
    tests/protocol/vdes/M20922VdeTerFrameBoundaries.test
    tests/protocol/vdes/M20922VdeTerLateRacRetry.test
    tests/protocol/vdes/M20922VdeTerModeTransition.test
    tests/protocol/vdes/M20922VdeTerPriority.test
    tests/protocol/vdes/M20922VdeTerRacRetry.test
    tests/protocol/vdes/M20922VdeTerRacTiers.test
    tests/protocol/vdes/M20922VdeTerReservedModes.test
    tests/protocol/vdes/M20922VdeTerResourceRelease.test
    tests/protocol/vdes/M20922VdeTerResourceRequest.test
    tests/protocol/vdes/M20922VdeTerSameFrameGrant.test
    tests/protocol/vdes/M20922VdeTerShipBroadcastControlled.test
    tests/protocol/vdes/M20922VdeTerShoreBroadcast.test
    tests/protocol/vdes/M20922VdeTerShoreToShip.test
    tests/protocol/vdes/M20922VdeTerShortData.test
    tests/unit/VdesSlotClock_1.test
)
for mode in release debug; do
    MODE=$mode tests/run-test --jobs 3 "${fixtures[@]}" || exit 1
done
```

## A further 132 conditional requirements

A second set of 25 fixtures covered 533 simulation runs in each build.
At that stage, 33 of 132 mandatory decisions had verified observations,
29 had partial evidence and 70 remained conditional. In particular,
V5S-031 requires acknowledgments, which the uplink and downlink both
demonstrate. V5S-036 also requires a single ship and satellite per
session. The [two-satellite comparison](qualification.md#can-another-satellite-change-an-active-transfer)
distinguishes withdrawals by satellite ID. On a shared frequency the ship
can exclude a conflicting grant by training code or by a configured
delay bound. With indistinguishable observations it still accepts the
replacement. The [coordinated profile](qualification.md#coordinated-satellite-grants)
qualifies distinct fixed codes in both assignments.

The satellite checks cover the access-class distinction and the rolling
15-minute quota with actual RF, all six default channel plans, independent
Link ID 20 CRC-16 vectors, and independently constructed paging and request
fields. One access-class fixture presents both a short message and a resource
request to the ship. Class 1 permits the request and rejects the short message.
Class 2 reverses those outcomes. The busy value was checked for short data.
The quota comparison delays the fourth transmission until the oldest of three
has aged out. Both access-class cases and both quota cases are selected explicitly.
On default pairs A and B the first two logical channels carry the bulletin and
announcement signaling. The fixture checks that those same intervals are
unused on pairs C through F. In the RAC draw test, two guarded layouts each
exercise all 37 allowed indices. The ordinary 259-draw comparison checks for
imbalance using RF departure times. The chosen opportunity moves into the next
subframe when a full five-slot burst will no longer fit in the current window.

The uplink-history fixture associates each Message 13 with its session, checks
all 200 bits from an independent allocation-position model, and forces the
loss of selected fragments to exercise zero through three retries. It observes
retry exhaustion in one ship session while the other completes. Another fixture
changes the renewal from six subframes of 30 allocated bursts to seven or more,
then compares retransmission positions and bytes. Neither one tests the
combination of a missing acknowledgment and a later mask revealing a lost
fragment, so that part of the provisional-acknowledgment requirement remains
partial. The later [relay comparison](qualification.md#which-ship-receives-a-forwarded-segment)
follows a ship-to-ship transfer through two separately acknowledged hops.
It includes a two-fragment downlink and a missing-route control.

The [terrestrial signature checks](qualification.md#which-signed-bulletins-change-mobile-access)
compare mobile transmissions after valid and invalid updates on all three
supported bulletin layouts. They also check that the verifier rejects
a different 256-bit curve. Other fixtures force each rank of a
candidate set and move a peer's allocation between two lanes. They check the
actual departure and exclude data opportunities in later frames until those
frames begin. These comparisons exercise the selected slot maps and occupancy
rules. They do not exhaust priority cases, all control roles, or all slot
function exclusions. The adaptation trials measure the new fragment capacity
and compare every byte across the Link ID transition. An older missing fragment
delays the switch until a clear mask. The one-slot observation measures RF
airtime for the two exercised Link IDs. The fixed length comparison measures
information-block bytes. The [transmitter checks](qualification.md#what-bits-reach-the-transmitter)
also count the mapped bits for all three terrestrial VDE Link IDs.
For A4-4.6 packet contents, the checks interpret the phrase “zero padding” as
the named padding message, which A4-4.9.13 gives the one-byte type value 81.

The ASM tests compare actual center frequencies within a MITDMA chain and
across independent chains, source identifiers in decoded independent vectors,
and spare payload bits in Message 1. Packet-radio observations verify the
center frequencies on ASM 1 and ASM 2. A later check covers the second
power setting under [ASM access and timing](#asm-access-and-timing).
The 25 kHz channel spacing remains open.

The [encoder comparison](qualification.md#how-is-each-encoder-stage-checked)
covers coding and scrambling for all modeled Link IDs. Burst ramps,
symbol modulation, filtering and CDMA spreading require baseband observations.
Other open checks include terrestrial service-area and bulletin coordination between control stations,
concurrent segment identifiers, the signed-segment input and wire fields, and
satellite allocation replacement with a new Link ID and alternate RAC format
selection. The antenna-footprint
fixtures compare RF policy across explicit range, elevation and EIRP thresholds,
but they hold pointing fixed.

## Which mapped requirements have direct evidence?

An earlier review of 101 mandatory decisions recorded 50 as verified,
40 decisions with partial evidence and 11 decisions needing a discriminating
check. The ASM follow-up below adds direct access and timing comparisons and
sets the applicability boundary for repeating stations.
The [ledger](../../../audit/campaign/observations.csv) records the exact
run ranges. For example, the ASM load cases bracket both transitions with
224, 225, 675 and 676 occupied slots. They compare the next radio departure
with the first eligible opportunity after the corresponding delay.

The [mandatory checks](../../../audit/campaign/mandatory-checks.csv) record
the stimuli and observations needed to exercise field constraints, access
refusals and retry limits.

## ASM access and timing

The [delivery access fixture](../../../../../tests/protocol/vdes/M20922AsmDeliveryRatdma.test)
forces the sending station's first random-access draw to succeed or fail,
with both stations starting under the same channel and traffic conditions.
One forced decline shifts the first Message 4 or Message 6 radio departure
from UTC slot 2250 to 2251. For Message 4 the destination's access draw varies
independently. Its decline delays Message 5 by one more slot, with the same
source, destination, session and channel tying the reply to its request.
The two-block MITDMA case moves the one-slot opening burst by the same amount
and checks that its reservation points to the second burst. These comparisons
exercise the RATDMA rules in A3-4.5.7.2, A3-7.7 and A3-7.9. The radio launches
also confirm 161.950 MHz and 162.000 MHz at both 1 W and 12.5 W in the scalar
radio model. Each launch checks the assigned center frequency and the measured
power. Test evidence for the 25 kHz channel spacing requires a channel-grid
check because the two ASM assignments are 50 kHz apart.

A3-4.5.3 excludes co-located functions from ASM candidate selection when they
are inactive or absent. In the [live reservation fixture](../../../../../tests/protocol/vdes/M20922AsmLiveRatdma.test),
the same reservation reaches the ASM2 receiver radio in runs 24 and 25. With
ASM2 enabled at the candidate selector, the reservation shifts the ASM1
departure from slot 2723 to 2724. With ASM2 disabled, the ASM1 burst uses
slot 2723. The comparison covers the second ASM channel. The corresponding
paired configurations for AIS and VDE remain open.

The [standalone limits fixture](../../../../../tests/protocol/vdes/M20922AsmStandaloneLimits.test)
compares one-, two- and three-slot Message 6 bursts on both channels. Under
low load the next queued request departs at the first UTC slot at or after
the end of RF plus one second per occupied slot. The
[chain fixture](../../../../../tests/protocol/vdes/M20922AsmChainQuietAndDuty.test)
uses the measured end of the last burst and the total number of occupied slots
in the chain to calculate the corresponding departure, comparing all three
load multipliers in Table 21. In the individual addressed loss runs, each
Message 5 reaches the sender's receiver and is discarded before MAC processing.
The same Message 4 session transmits once and retries three times, then reports
that it received no acknowledgment. Successful controls on both channels
finish after the first reply.

### ASM repeater applicability

Tables 26–33 describe the repeat indicator for a station that forwards an
ASM message received over the link. The indicator counts repeats, with value
3 ending forwarding. The modeled ASM receiver decodes arriving messages for
delivery, presentation, reservation tracking or acknowledgment. ARDORA's
configured AIS relay instead takes eligible AIS reports from the co-located
AIS receiver, checks the AIS input's repeat indicator and encapsulates the
report as ASM Message 0. Source-level ASM retransmission uses the separate
retransmit flag. The repeat-count field definitions and terminal-value
requirements for the ASM-to-ASM repeater role are outside this model profile.

All 58 runs across the four ASM fixtures in this section passed in release
and debug with OMNeT++ 6.5.0 and INET 4.8.0.
