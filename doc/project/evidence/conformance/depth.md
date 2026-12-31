# ARDORA verification targets

The first pass prioritizes loss of delivery, incorrect use of a reserved
slot and premature release of a stored bundle. It replays the observations
behind every [partial mandatory decision](../../audit/campaign/partial-checks.csv)
alongside controls for clock selection, channel access, reporting and
JANUS coding. Run each selection in release and debug with the same inputs.
The [campaign](../../audit/campaign/README.md) records the limits of each comparison.

The [depth scale](status.md#verification-depth) applies separately to each
role and configuration below. An **edge** assessment needs the normal paths,
boundaries, prohibitions and faults for every mandatory rule in scope.
**Dynamics** also requires measurements of timing or feedback against
independently derived tolerances. The targets in [depth.csv](depth.csv) are
prospective. Leave achievement undeclared until a clause-by-clause review
shows that the catalog and executed comparisons meet the chosen level.
A reproduced limitation can count as an observation while its decision
remains partial.

## AIS

For [M.1371-6](../protocol/ais/standards.md), compare Class A clock selection
and transmission phase through source loss and recovery. Vary onboard UTC
independently of the shore source. At a shore receiver, pair Messages 4
and 20 from the same foreign base and bracket 120 nautical miles. Compare
random access with authorized fixed access to the same reserved slots
(I2C-085). The [existing checks](../model/ais/qualification.md) distinguish
locally advertised reservations from this foreign-base case.

## VDES ASM

Under [M.2092-2 Annex 3](../protocol/vdes/standards.md), measure the first
eligible broadcast after the preceding transmission ends. Bracket each
load threshold and check the occupied-slot count, access draws and actual
departure. Keep the fractional probability profile separate from the open
interpretation of Table 19 (V3A-061).

## VDE-TER

For M.2092-2 Annex 4 simplex service, follow the ship's request through the
shore grant, renewal and release. Measure the first and last eligible slots,
vary renewal timing and keep retry exhaustion distinct from fresh access.
The [terrestrial evidence](../model/vdes/qualification.md) describes the
configured slot grid and recovery controls.

## VDE-SAT

Under M.2092-2 Annex 5, compare the selected satellite with a rival and a
legitimate change of grant. Check the ship's channel, each fragment and the
recipient of the completed transfer (V5S-036). For downlink loss, distinguish
current status from history and bound actual retries independently of the
interpretation of a final loss report (V5S-004). See the
[paired controls](../model/vdes/qualification.md#asm-retries-and-satellite-transfers).

## JANUS

Use [ANEP-87 A v2](../protocol/janus/standards.md) with packet version 4.
Compare the baseline bytes and tone sequence with independent vectors,
then vary busy windows through the contention limit. Check detection,
backoff and the time of transmission or drop. The
[Band B comparison](../model/janus/campaign.md) controls for chip rate.
Legacy reception, cargo and physical modem performance have separate scope.

## BPv7

For the [RFC 9171 profile](../protocol/bpv7/standards.md), follow each
bundle identity through dispatch, forwarding, reassembly and expiry.
Leave a gap for one identity while completing another. Check each retention
constraint and the delivered bytes (BP5-069, BP5-092 and BP5-093). Compare
report generation with the defaults and explicit enablement. BP5-006 also
requires a deployment decision about traffic risk and return capacity.

## TCPCLv4

Under RFC 9174, compare active and passive endpoints using the fixed peer
profile. Exercise valid and refused session negotiation, segmentation,
interrupted transfers and reconnection. Repeat with mutual TLS and verify
the peer identity on each new connection (TC4-058). The
[qualification report](../model/dtn/tcpclv4-qualification.md) distinguishes
independent wire observations from tests using two ARDORA endpoints.
