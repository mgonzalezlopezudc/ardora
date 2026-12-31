# VDES profile review and satellite sharing

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards](../../protocol/vdes/standards.md), [Coverage](coverage.md), [Inventory](../../standard/inventory/README.md)

The [mandatory VDES checks](mandatory.md) cover access, feedback and
terrestrial transfers under selected operating conditions.

**The tested power ceiling left two terrestrial links exposed.**
In the six-link experiment, a satellite transmitting at the configured
3.125 W ceiling cost each of the two weakest links 16 of 192 terrestrial
messages. Exclusive pair A preserved all 192 on both links. For this
workload, choose exclusive operation when terrestrial delivery takes
priority and receiver margin is unknown. The mean satellite delay cost
was 16.0 s per segment. The [paired arrival analysis](sharing-sensitivity.md)
shows which messages disappeared and why the mean delay changed.

## What changes at the sharing boundary?

[ITU-R M.2092-2](../../protocol/vdes/standards.md) A1-2.1 (PDF p. 8)
sets a power flux density limit at a shipboard vertical dipole in each
4 kHz band. The applicable limit changes with elevation. Annex 6 §4
(PDF pp. 158–159) covers sharing with and without shore coordination.
ARDORA's [satellite MAC](../../../../../src/ardora/linklayer/vdes/sat/VdeSatMac.cc)
uses the configured minimum elevation and minimum slant range as a
conservative bound on the footprint. Set a positive minimum range,
since zero disables this check. A separate operator setting can
limit shared power. The standard supplies the mask. The method of
bounding the footprint and the operator ceiling are model choices.

The [new footprint test](../../../../../tests/protocol/vdes/VdeSatFootprintBoundary.test)
uses a fixed physical path of 1,200 km at 80° and a 12.5 W downlink.
Only the declared limits change. This lets a peer see the effect of
the admission decision without also changing propagation. The modeled
central 4 kHz contains 4/72 of the Link 28 power. With a short vertical
dipole, the corresponding power flux density in W/m² is

```text
P × (4/72) × 1.5 × cos²(elevation) / (4π × range²)
```

With range in metres, equating this expression to the linear mask
gives 1,129,407.72 m at 55° and 575,715.22 m at 65°. The observation
uses [on-air Link IDs and power](../../../../../tests/protocol/vdes/VdeSatBulletinTestSupport.h)
and checks the actual received spectrum by numerical integration.

| Runs | Declared lower bounds | Power ceiling | Observed choice in order |
|---|---|---|---|
| 0–1 | 55°, 1,129,407 then 1,129,408 m | 12.5 W | Exclusive A, shared C |
| 2–3 | 723,000 m, 59.9999° then 60° | 12.5 W | Exclusive A, shared C |
| 4–5 | 65°, 575,715 then 575,716 m | 12.5 W | Exclusive A, shared C |
| 6–7 | 65°, 575,716 m | 12.499999 then 12.500001 W | Exclusive A, shared C |

All eight cases passed in debug and release. Run 5 also establishes
admission at exact equality with the operator ceiling. At 60° the mask
changes from just under −134.05 to −134 dBW/m² per 4 kHz. A check
that interpolated through this step would miss a decision boundary.
The 16 µW terrestrial transmitter at 1 km used seed 702. Its 24
messages followed the same slots and arrival intervals across all eight
cases. All reached the application at reception end. One packet was in
flight at the start of satellite transmission exposure and another
started during exposure. The satellite recipient received all three
900-byte segments addressed to it.

### Why a footprint just below 45° needs a separate check

The mask at 44.9999° is almost −141.8 dBW/m² per 4 kHz. A footprint
starting there also includes 45°, where the limit tightens to −142.
ARDORA combines the larger dipole gain at the lower elevation with the
stricter of the two limits. At 43.5° the lower edge already imposes a
stricter limit of −142.04. Testing both angles distinguishes this policy
from always using the mask at either the lower edge or 45°.

The [lower footprint test](../../../../../tests/protocol/vdes/VdeSatLowerFootprint.test)
holds the physical path at 1,200 km and 54.4°, with both the transmitted
power and the operator ceiling at 2.5 W. Each pair brackets the range
found by solving the same flux equation with the applicable bound.

| Runs | Minimum elevation | Last exclusive range (m) | First shared range (m) |
|---|---:|---:|---:|
| 0–1 | 43.5° | 1,181,235 | 1,181,236 |
| 2–3 | 44.9999° | 1,146,199 | 1,146,200 |
| 4–5 | 45° | 1,146,197 | 1,146,198 |
| 6–7 | 45.0001° | 1,146,188 | 1,146,189 |

All eight runs passed in both builds. At each lower range, the satellite
announced Link ID 25 and sent one fragment at 161.9125 MHz in 50 kHz.
One metre above it, the grant and the transmission switched to Link ID
28 at 161.8375 MHz in 100 kHz. The probe checked power, all 500
delivered bytes and successful completion after reception. These cases
isolate the modeled admission decision. No terrestrial traffic was
present in this second experiment.

## V55 service outcome

The [432-run experiment](../../../../../tests/protocol/vdes/M20922VdesUncoordinatedSharing.test)
holds terrestrial traffic fixed across nine policies, with six link
settings and eight independent access seeds per setting. The two
stress profiles extend the [earlier four-link audit](../../../../../audit/conformance-current/v55-uncoordinated.md).
The [six-link baseline](../../../../../audit/baseline/v55.md) describes
the synthetic powers and topology. Each cell below counts distinct
terrestrial deliveries from 192 attempts. The satellite is 1,200 km
away at 54.4°. Its control traffic remains active in the data-off case.

| Terrestrial transmitter | Data off | C at 12.5 W | C at 6.25 W | C at 4.6875 W | C at 3.125 W | A at 12.5 W |
|---|---:|---:|---:|---:|---:|---:|
| 8 µW at 1 km | 192 | 180 | 192 | 192 | 192 | 192 |
| 16 µW at 1 km | 192 | 192 | 192 | 192 | 192 | 192 |
| 800 µW at 10 km | 192 | 180 | 192 | 192 | 192 | 192 |
| 4 µW at 1 km | 192 | 176 | 176 | 180 | 192 | 192 |
| 3 µW at 1 km | 192 | 176 | 176 | 176 | 176 | 192 |
| 2 µW at 1 km | 192 | 176 | 176 | 176 | 176 | 192 |

In runs 220 and 292, message 9 arrived in slot 6984 between
186.240003 and 186.265837 s. The receiving application got it at
4 µW and missed it at 3 µW. Both trials used 3.125 W shared power.
At that power, 16 transmissions per profile overlapped the satellite
at reception, four already in progress and twelve starting during
the burst. The two weakest links lost all 16. A missing ceiling and an
insufficient ceiling both reproduced exclusive operation. At the exact
3.125 W ceiling the shared losses returned. Mean segment delay was
31.1940 s on C and 47.1939 s on A for the same offered satellite load.

The [checker](../../../../../tests/protocol/vdes/check-uncoordinated-sharing.py)
compares transmission and reception intervals before counting
deliveries. The 23,364 lines beginning with `V55 ` were byte-for-byte
identical across release and debug. In each build the checker rejected
six independent changes to the saved events. They removed the run 220 receipt, inserted it in
run 292, shifted a terrestrial arrival, deleted satellite bursts,
removed a segment receipt or duplicated a terrestrial receipt.

**V55 remains partial.** Decision V6-042 concerns harmful interference.
The experiment uses preservation of every control delivery as a strict
service criterion. A mask comparison and the sampled losses cannot
settle a regulatory classification. Known shore assignments under
V6-032 and V6-033 require the separate [live-grant checks](../../../../../audit/conformance-current/v55-live.md).

## Seven profile checks

The following runs connect the [protocol checks](../../protocol/vdes/checks.md)
to tested configurations. Decision IDs identify the relevant question.
One passing configuration does not settle every condition of that decision.

| Area | Evidence and scope | Remaining boundary |
|---|---|---|
| Equipment and channel plan | [Bulletin channels](../../../../../tests/protocol/vdes/M20922VdeTerTbbChannels.test) 0–1 isolate channels 1024 and 2024 before one controlled mobile departure. Four named error controls reject incompatible widths or messages. Compare V1-048–049 and V4W-035. | Repeat across all selected legs, widths and service roles before generalizing. |
| Application-specific messages (ASM) | [Addressed delivery](../../../../../tests/protocol/vdes/M20922AsmAddressedDelivery.test) 0–1 drops the first individual acknowledgment on each band. The probe checks the reply frequency against the original transmission and separates scheduled sessions (V3T-010). | Acknowledgment evidence does not cover every segmentation or error path. |
| Terrestrial VDE | [Service area](../../../../../tests/protocol/vdes/M20922VdeTerServiceArea.test) 0 checks the active terrestrial bulletin board at 4.9 s and its absence at 5.5 s after crossing the boundary (V4W-048). | A lost board and a successful subsequent autonomous transfer need distinct observations. |
| Satellite VDE | [Allocation](../../../../../tests/protocol/vdes/M20922VdeSatAllocation.test) 0 suppresses four type 12 allocations. A 170-byte submission at 64 s receives no allocation. A second submission at 150 s succeeds with verified segment bytes. | See the grant and acknowledgment checks below for the tested channel and retry limits. |
| Shared equipment | [AIS and ASM](../../../../../tests/protocol/vdes/M20922VdesAisAsmPriority.test) tests the competing transmissions. [Service area](../../../../../tests/protocol/vdes/M20922VdeTerServiceArea.test) 1–3 protects reception in slot 12 and checks ASM in slot 20 or 25 when AIS occupies 20 (V1-024). | Late claims during active transmissions need separate treatment. |
| Packet-level radio | [ASM timing](../../../../../tests/protocol/vdes/M20922AsmPhyTiming.test) 0–1 checks both 16 kHz channels, Link IDs 1, 2, 3, 5, 6 and 7, and the 2249 to 0 transition. | [Coding, spreading and overlapping bulletin waveform detection](coverage.md#physical-layer-exclusions-f19-and-f20) require waveform evidence. |
| Terrestrial and satellite coexistence | The footprint and V55 trials above exercise V1-043–047, V5R-030 and V6-040–042 with no shore assignments. | Extend to other receiver margins and traffic densities before selecting operational limits. |

### What a successful allocation establishes

The [uplink rollover test](../../../../../tests/protocol/vdes/M20922VdeSatUplinkAckRollover.test)
separates grant timing from eventual delivery. Across cases 0–9 the
ship requests resources with message 20. The satellite answers with
message 12 in the announcement signaling channel, naming the ship,
session, Link ID 21 and logical channel 7. The probe checks the slot
and session of all 206 original fragments against the grant and
subsequent renewals (V5A-024–026 and V5S-045).

The acknowledgment names the satellite, ship and session (V5W-093)
and carries 200 history bits. After 30 allocated
positions, the first 170 bits must still be set because they precede
the allocation. The probe reads all 200 bits from the wire, oldest
first, and checks the renewal field (V5W-094, V5W-100–101). Cases
2–9 substitute renewals of six through thirteen subframes and suppress
later feedback at the ship. With 30 opportunities per subframe, six
subframes give 180 positions, leaving no retry after position 200.
Seven give 210, allowing ten retries. The probe checks the retried
bytes and the final timeout. A Link ID change during the session
would require another test of the history reset (V5W-102).

The distinction between bursts and fragments matters here. After the
first 30 fragments, 176 originals remain. In the seven-subframe case,
24 unused opportunities complete the history window before the ten
retries. Counting 200 *transmitted fragments* would give a different
result. [V5S-018](../../standard/itu/r-m2092-2/requirements/vdes-a5-session.csv)
records both units in A5-3.12. This result identifies the model's
counting rule while leaving the wording open to clarification.

### Reading a Link ID in the packet model

The probes identify a mode from grants, packet size, occupied band and
decoded data. Whether a transmitter also emits an identifier inside
the waveform is a separate question. In the
[pinned M.2092-2 edition](../../standard/inventory/sources.csv),
A2-1.2.3.4 on PDF page 15 makes a general statement about omission on
satellite links. The mode tables permit a more specific check. Subtract
the two ramps, synchronization, pilots and net symbols from each burst.

| Mode | Table | Total − ramps − sync − pilots − net | Remaining symbols |
|---|---|---|---:|
| ASM 4 | 7 | 691 − 8 − 27 − 0 − 640 | 16 |
| Uplink 21 | 9 | 627 − 28 − 27 − 0 − 556 | 16 |
| Uplink 22 | 9 | 2,419 − 28 − 27 − 0 − 2,348 | 16 |
| Uplink 23 and 24 | 9 | 2,419 − 28 − 27 − 71 − 2,277 | 16 |

These remainders agree with the 16-symbol field in the corresponding
table entries. Table 9 separately specifies zero for Link ID 20 and
marks Link ID 23 as optional, exempting it from testing.
Use the individual mode tables when constructing waveform tests and
retain [V2E-040](../../standard/itu/r-m2092-2/requirements/vdes-a2-encoding.csv)
and [V2M-018](../../standard/itu/r-m2092-2/requirements/vdes-a2-modes.csv)
as the record of the conflicting general statement.

## Scope of the outstanding decisions

At the start of this review, the [applicability list](../../standard/inventory/applicability.csv)
held 964 VDES decisions. The [catalog mapping](../../standard/inventory/catalog-links.csv)
now connects V1-043–047 and V5R-030 to M20922-FLUX, and V5W-093–094
and V5W-100–101 to M20922-SAT. Those ten links initially left 771 conditional,
144 awaiting a profile choice and 39 outside the packet model.
The subsequent profile review assigned 53 of the 144 to specific
configurations and excluded 90. V1-022 still needs an external
equipment specification. V4A-173 adds one conditional mobile access
case after review of the source discrepancy. This leaves 825 conditional
entries, 129 exclusions and one profile question.
The tables retain the original counts so readers can trace the change.
Each group includes only decisions with that status at intake, and can
contain several independent obligations requiring different tests.

### Conditional decisions

| Intake group | Count | Condition for testing |
|---|---:|---|
| V1-043–047 | 5 | Fix the receiving antenna, elevation, spectrum and footprint. Run the boundary tests separately from the service comparison. |
| V2E and V2M | 84 + 49 | Select direction, bandwidth and Link ID. Compare packet length and RF time in the packet model. Coding and bit order through the modulator need a waveform reference. |
| V3A and V3L | 30 + 83 | Select ship or shore, active ASM bands, random, incremental or fixed access and the relevant loading window. Treat optional carrier sensing separately. |
| V3T and V3W | 38 + 33 | Choose the message type and addressed or broadcast service. Pair acknowledgment loss with intact delivery and inspect the block mask, session and retry. |
| V4A and V4W | 134 + 139 | Select simplex or duplex and controlled or autonomous access. Bind each session to a board version, logical channel and actual RF leg. Use unsigned traffic for the current transport profile. |
| V5A, V5S and V5W | 42 + 26 + 112 | Select the satellite pair, direction and service. Check the bulletin, grant, fragment index, acknowledgment window, retry and recipient bytes for the same session. |
| V6-010–013 and V6-051 | 5 | Enable a controlling shore station. Inspect the assigned bulletin slots and frequencies against competing claims. These rules cannot be inferred from the no-shore V55 run. |
| **Total** | **780** | A trigger must hold before a requirement can be credited. |

### Decisions awaiting a profile choice

| Intake group | Count | Recommended treatment |
|---|---:|---|
| V1-015–023 | 9 | Resolve the referenced annex and equipment role before assigning a test. Keep application identifiers and external references explicit. |
| V1-024–033 | 10 | Verify observable service priority, operating modes, concurrency and configuration at the radio and socket. Qualify signature and authentication capability separately. |
| V1-036–038, 048–049, 073–083 | 16 | Select the ship or shore band plan for AIS, ASM and VDE. Separate satellite reception of AIS and ASM from satellite VDE. Check that satellite-exclusive channels are excluded from terrestrial access. |
| V1-085–090, 095–097 | 9 | Compare endpoint identifiers and socket delivery first. Continuous receiver operation and low-power equipment classes require their own configurations. |
| V2M-051–067, 087–089 | 20 | Sixteen modulation and error-vector decisions require symbol or laboratory evidence. The other four need an antenna and effective radiated-power profile. |
| V4A-034–038, 202 and V4W-009–010, 012–013, 015–017 | 13 | Five signature decisions and one presentation interface decision require separate profiles. Seven radio decisions need independent transmitter or receiver measurements. |
| V5R-005, 010–011, 026, 030 | 5 | Select orbital geometry and the applicable footprint. The new tests constrain the downlink guard. Orbit design and antenna pointing need separate validation. |
| V5R-020, 022–024, 080 | 5 | Qualify frequency error, ship transmitter, antenna, noise and transmission accuracy independently. |
| V5R-035–036, 043–044, 081, 083, 101 | 7 | Specify the duplex policy, allowed link configurations and whether adaptation is enabled. Confirm mode changes with actual grants and bursts. |
| Remaining V5R review rows in 051–110 | 46 | Constellation, spreading, pilots, interleaving and multi-signal detection need waveform evidence. A successful packet decode cannot establish these operations. |
| V5S-070 | 1 | Review the satellite presentation interface against the Annex 4 reference. |
| V6-043–046 | 4 | Distinguish operator coordination, ship-side decoding of channel and resource assignments, and reception of overlapping waveforms. The one-satellite case cannot establish coordination between operators. |
| **Total** | **145** | These groupings do not change the inventory automatically. |

The remaining 39 exclusions consist of 18 V2M and 21 V3L equipment
decisions. Preserve them for hardware qualification. The review still
requires an individual clause-to-assertion check before promoting each
conditional decision to a verified claim.

## Reproduce the measurements

All ten selected test files passed in release and debug with OMNeT++
6.5.0 and INET 4.8.0 with OSG (`d32fbda99f`). With matching ARDORA and INET libraries built for
each mode, run the following selection from the repository root in
the configured Bash environment. The two footprint tests include
eight scenarios each. The 432 uncoordinated trials use access
seeds 701–708 and run for 300 simulated seconds each.

```bash
for mode in release debug; do
    MODE="$mode" tests/run-test --jobs 2 \
        tests/protocol/vdes/M20922Asm{AddressedDelivery,PhyTiming}.test \
        tests/protocol/vdes/M20922VdeTer{ServiceArea,TbbChannels}.test \
        tests/protocol/vdes/M20922VdeSat{Allocation,UplinkAckRollover}.test \
        tests/protocol/vdes/M20922Vdes{AisAsmPriority,UncoordinatedSharing}.test \
        tests/protocol/vdes/VdeSat{FootprintBoundary,LowerFootprint}.test || exit 1
done
```
