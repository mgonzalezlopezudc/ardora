# V55 live grants and default ship-to-ship access

**V55 remains partially covered.** Live grants now protect both tested
terrestrial directions. A weak receiver outside shore coverage can still
lose unreserved traffic during a shared downlink.

The [earlier V55 review](v55-sharing.md) established that a coordinated
calendar could protect a weak terrestrial message. It left open what
happens when a shore station assigns resources after that calendar is
set. This review starts from `29579594` and keeps the calendar empty in
the new cases.

## What the station can know

ITU-R M.2092-2 §A6-4 (printed pages 156–157) gives shore assignments
priority within coverage and recommends use of the default terrestrial
bulletin outside coverage. It does not prescribe a backhaul protocol.

The coordinated profile connects one shore MAC to the satellite through
`coordinatedShoreMac`. When the shore transmits a duplex downlink grant
or renewal, an ideal backhaul conveys its activation and expiry to the
satellite immediately. The satellite conservatively protects the whole
upper-band interval, including unused slots between fragments. It has
no access to the terrestrial recipient's queue or delivery result.
An empty module path leaves this coordination disabled.

## Power flux density

The footprint check uses two operator-supplied lower bounds, slant range
and elevation. A zero minimum range disables the check. For a positive
range, the scheduler estimates the strongest 4 kHz of Link 28 at a
vertical dipole. It multiplies free-space flux by the ideal spectral
fraction 4/72 and the dipole gain 1.5 cos² θ. The bound accounts for
the downward step in the §A1-2.1 mask at 45°. When the estimate exceeds
the limit, the scheduler selects exclusive pair A before fragmentation.

The bounds must describe the entire protected footprint. This is a
scalar propagation model with an ideal spectrum. It cannot certify
radiated emissions or compensate for an incorrect footprint.

The table compares the predicted peak of a candidate shared burst with
the mask. Positive excess calls for fallback in this profile. Runs
56–59 cover both shore-controlled and default maps. Runs 61 and 62
isolate the effects of range and power respectively.

| Mode 28 run | Minimum range | Elevation | Power | Excess | Expected pair |
|---|---:|---:|---:|---:|---|
| 56, 57 | 1,200 km | 54.2° | 12.5 W | +0.068 dB | A |
| 58, 59 | 1,200 km | 54.4° | 12.5 W | −0.080 dB | C |
| 61 | 1,180 km | 54.4° | 12.5 W | +0.066 dB | A |
| 62 | 1,200 km | 54.2° | 6.25 W | −2.942 dB | C |

## Live upper-band grants

[Fixture 332](../../tests/protocol/vdes/M20922VdesSharedMode28.test)
sends 1,500 bytes from a shore application to ship 244001003. The probe
checks the actual Message 4, then seven upper-band fragments on lane 1
and the reassembled bytes. The two final fragments use slots 4711 and
4717 in frame 52. Both would fall inside the initial satellite data
interval. A 500-byte trial finished before this interval and would have
tested only a reservation.

| Run | Shore grant | Satellite observation |
|---|---|---|
| 52 | Frame 40, active from 52 | Satellite data withheld as a terrestrial delivery control. |
| 53 | Same grant | Exclusive A carries the segment at 125.598 s. |
| 54 | Frame 40, active from 41 | The grant expires before the conflict. C carries data at 125.598 s. |
| 55 | At 124 s, after the satellite assignment at 122.398 s | C skips the conflicting burst and transmits at 144.798 s. |
| 60 | Same late grant as 55 | The satellite recipient has no terrestrial interface. The independent terrestrial sender and recipient are unchanged. |

The receivers get their respective segments in runs 53–55 and 60.
Runs 54 and 55 distinguish application delivery from sender confirmation.
The dual-service satellite recipient emits no Message 29 and the sender
reports `VDE_NO_ACK`. In run 60 the satellite-only recipient reports
the skipped burst and then the successful one. The probe checks the two
current loss bytes against 0xff and 0xfe at slots 5105 and 5825.

## Outside shore coverage

[Fixture 333](../../tests/protocol/vdes/M20922VdesTerSatelliteSharing.test)
runs 0 and 1 use no shore station. The receiver checks the two terrestrial
payloads and their source and destination identifiers. Under §A4-4.14,
Figure 28, the upper random-access slots are 31 × 90 + 9 × 6 = 2844
and 47 × 90 + 7 × 6 = 4272 for these seeded draws. The exact draws
are regression expectations. Both occupy allowed positions on the
161.8375 MHz default channel. In run 0 a different vessel also sends
a lower-band satellite data fragment at slot 4272. Run 1 omits the
satellite data transfer. The bands are separate in this comparison.

## Competing lower-band traffic

Runs 2–4 of fixture 333 place the two services on overlapping spectrum.
The shore grant in slot 4014 assigns lower logical channels 7 and 8
to ship 244001002. The grant becomes active in frame 47. Seven
terrestrial fragments occupy lane 2, starting at slot 4232 and ending
with the fragment in slot 4268.

| Run | Terrestrial delivery | Satellite uplink |
|---|---|---|
| 2 | 1,500 bytes at shore | No satellite data |
| 3 | Same 1,500 bytes at shore | First data at 4264, all 500 bytes delivered |
| 4 | No terrestrial transfer | First data at 4262, all 500 bytes delivered |

The sixth terrestrial fragment uses 4262. The probe checks the whole
satellite RF interval against each reserved lane slot across all three
frames. The satellite sender is a different ship from the terrestrial
sender. The comparison therefore tests a decoded assignment beyond
local transmitter arbitration.

## Negative controls

Temporary release configurations produced six expected failures.
Disconnecting the shore feed in 53 selected the wrong data mode.
In 55 it allowed shared RF inside the grant. Disabling the mask check
in 56 or declaring 1,200 km for the 1,180 km case in 61 allowed the
wrong mode. Advancing the lower grant by a frame in fixture 333 run 3
failed the assignment check. Changing the first destination in run 0
failed the default-channel message check. None of these configurations
contributes a passing regression result.

## Independent reassessment

**V55 remains partially covered in debug and release.** The first
test-only review identified a missing live lower-band recipient and
a mask test that an elevation-only decision could pass. The final
fixtures address both. A second independent review considered the
revised tests against the same edition. Both reviews used only test
sources, fixture helpers and the standard. The coordinator checked
the findings against the executable comparisons.

The remaining limitation has high impact and high confidence. In
fixture 332, compare runs 21 and 22. With the default map and no
prior reservation, a weak terrestrial message arrives in the silent
control and is lost during shared downlink operation. Runs 32 and 40
demonstrate successful protection when the operator knows the slot.
The [interference sweep](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
also measures a local outage of 89 frames. These are service outcomes.
The standard's recommendation against harmful interference and the
numeric flux limit are distinct. A simulated outage alone cannot settle
the formal classification of harmful interference.

The discriminating case is a weak default-map receiver with no prior
slot reservation. Compare repeatable delivery with a satellite-silent
control while varying the actual access slot independently of the
satellite. A solution must specify what information the operator has
about the protected service. Reading a vessel's private queue would
invalidate that comparison.

## Verification

The native replay uses OMNeT++ 6.5 and INET 4.8. The two changed fixtures
select 63 and five runs. The 66-case interference sweep remains a stress
experiment. The satellite bulletin encoding fixture checks all six
default pairs independently. The on-air probe now also reads all six
pairs from actual broadcasts. Only pairs A and C carry the tested data.

Debug validation rejected the initial NED signal type when the first
live upper grant was emitted. The final declaration follows the local
custom-signal convention. The satellite checks the window type on receipt.
All 63 Mode 28 cases then passed in both modes.

| Selection | Debug | Release |
|---|---:|---:|
| Native fixtures, zero skips | 404/404 | 404/404 |
| Fixtures using the satellite helper, included above | 34/34 | 34/34 |
| Configurations across the four reviewed fixtures | 135/135 | 135/135 |
| Supplemental DTN cases | 19/19 | 19/19 |

The supplemental counts cover eight TLS transfers, eight independent
peer checks and three contact refusals per mode. The standards checks,
manual build and tracked fixture inventory passed. The audit remains
at 170 covered, one partial, six outside scope and one unresolved.
