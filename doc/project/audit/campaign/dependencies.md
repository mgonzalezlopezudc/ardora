# Supporting standards assessment

The [register](../../evidence/standard/index.md) adds 16 decisions across eight
supporting editions. All 16 have verified observations within their selected
profiles. The broader M.2092-2 reference to the Annex 7 procedure
(V3L-006) remains partial. The [ASM timing note](../../evidence/protocol/vdes/standards.md#optional-asm-carrier-sensing)
explains the model's treatment of a delayed burst.
These decisions concern particular fields, timers and interfaces.
They do not qualify whole standards.

The original assessment used working tree 0e9af880. The ASM follow-up
used the implementation and fixture changes on 71a67e5d. Both used
OMNeT++ 6.5.0 and INET 4.8.0 (d32fbda99f). The
[observations](observations.csv) identify each fixture and selection.
The [input manifest](inputs.sha256) pins their local sources. The
[paired results](dependencies.csv) record the project library and fixture
digests for both modes. The initial replay covered 17 runs across five native fixtures
and eight configurations across two routing drivers per build. The native
fixtures also invoke five named negative controls. The current selection adds 405 forwarding and
reuse runs plus 14 ASM sensing runs per build. That gives 444 scheduled
runs per build. The earlier 29-run AIS sensing comparison remains in
the AIS campaign. The current manifest counts the ASM observation
for M13715-003.

## Radio and numeric formats

The [terrestrial checks](../../evidence/protocol/vdes/checks.md) cover two
different boundaries. In M20922VdeTerTbbChannels runs 0 and 1, the
[bulletin observer](../../../../tests/protocol/vdes/VdeTerBulletinTestSupport.h)
compares actual transmitted frequencies with 157.200 and 161.800 MHz.
[CH-001](../../evidence/standard/itu/r-m1084-5/requirements/channels-profile.csv)
selects the numbering convention illustrated for channel 60. The
[slot map](../../../../src/ardora/linklayer/vdes/ter/VdeTerSlotMap.cc)
uses Appendix 18 for the channel 24 pair. The check cannot establish a
general conversion from an arbitrary designator.

[M13715-004](../../evidence/standard/itu/r-m1371-5/requirements/ais5-profile.csv)
covers the significance of fields in the
[bulletin encoder](../../../../src/ardora/linklayer/vdes/ter/VdeTerBulletin.cc).
The independent Table 43 vector starts with `0000000b` for 11 seconds.
An encoder and decoder that both reverse the field would fail the byte
comparison. This result says nothing about AIS modulation or bit stuffing.

The [numeric ledger](../../evidence/model/maritime/coverage.md) checks
FP-001 and FP-002 at the application boundary. For example, 11 is
1.011 in binary scaled by two cubed. With bias 1023 the exponent field
is 1026, giving `4026000000000000` in network order. The comparison uses
the transmitted record, so a matching decoder error cannot mask the
encoding. Sign handling for negative normal values and subnormal values
still need independent vectors.

## Acoustic routing and data

The [acoustic ledger](../../evidence/model/acoustic/coverage.md#routing-and-dataset-dependencies)
connects each of the following checks to its stimulus and selection.

- **IP-001 and HOST-001.** The [forwarding test](../../../../tests/protocol/underwaterrouting/Ipv4Forwarding.test)
  connects an INET router to two PPP links. Forty payload bytes plus
  eight UDP and twenty IPv4 header bytes exactly fill the 68-byte egress
  MTU. The far host sees one unfragmented datagram before reassembly,
  with the same addresses and identification and a TTL of 11 instead
  of 12. The router also receives a limited broadcast with TTL 12.
  Its absence on the second link cannot be explained by TTL expiry.
  The [acoustic overlay](../../../../tests/protocol/underwaterrouting/Flooding.test)
  independently accepts MTU 68, rejects 67 and checks HOST-002 on
  delivery. Its relays submit new UDP datagrams.
- **AODV-001 and AODV-002.** The [timer driver](../../evidence/model/acoustic/verify_aodv_timers.py)
  reads the effective parameters on the source, relay and sink in each
  [configuration](../../../../showcases/underwaterrouting/aodv.ini).
  With diameter 35, twice 35 times 0.2 s gives 14 s. Path discovery takes
  twice that value, so the 56 s route timeout sits exactly at the lower
  bound. The 40 ms control gives 2.8 s and 5.6 s. These checks cover
  configuration, leaving the lifetime field of an emitted reply untested.
- **OLSR-001 and OLSR-002.** The [isolated serializer](../../evidence/model/acoustic/OlsrIpv4WireProbe.cc)
  compares all 64 bytes of an independent packet after reconstruction.
  It accepts the eight-byte HELLO block and marks a two-byte block
  incorrect. The raw comparison delivered 6, 0, 9, 0 and 3 of nine offers
  in driver order. The byte comparison supplies the format evidence.
  Delivery counts alone cannot establish wire compatibility.
- **JSON-001 and JSON-002.** The [runtime reader](../../../../src/ardora/physicallayer/wireless/acousticimport/AcousticChannelData.cc)
  diagnoses repeated nested and escape-equivalent keys. Dataset policy
  makes uniqueness mandatory locally. Parser diagnostics for three
  nonfinite tokens distinguish syntax rejection from a later schema error.

## AIS allocation and access

[M13715-001](../../../../tests/protocol/vdes/M13715AsmReusePosition.test)
checks one ITDMA reservation at a fixed 200 m radio range. Without
either position, the AIS MAC marks the target unavailable and the ASM
coordinator returns tier zero. When both positions are available, the
same reservation reaches tier four. Both adjacent slots stay free in all
four cases. This verifies exclusion at the shared equipment boundary.

[M13715-002](../../../../tests/protocol/ais/M13716AisIntentionalMobileSlotReuse.test)
checks the AIS rule on the station that actually ranks reservations.
In run 4, slots 2251–2253 are free. The fourth candidate is 2255
(30 NM), ahead of 2254 (10 NM). The observer compares the complete set
and matches the selected slot with the first radio departure. The
[AIS selection algorithm](../../../../src/ardora/linklayer/ais/AisMacCandidates.cc)
orders equally eligible reservations by decreasing distance. The
[ASM scheduler](../../../../src/ardora/linklayer/vdes/asm/AsmMacAccess.cc)
instead pools whole tiers toward eight candidates. The AIS result
makes no claim about distance ordering inside an ASM tier.

[M13715-003](../../../../tests/protocol/vdes/M13715AsmCarrierSense.test)
uses a one-bit pulse on ASM 1. Run 0 confirms the default slot-boundary
start. Run 1 sends at 2,083 µs with sensing enabled. In runs 2–5 the
pulse ends one simulation tick before or after 833 µs, or starts one
tick before or after 1,979 µs. Only the two inside cases defer to the
next candidate. Each successful submission produces one complete
248-symbol burst and one peer delivery.

Runs 6–8 compare a brief in-band pulse, a weak pulse and a pulse on ASM 2.
Runs 9 and 10 expire during sensing or between the decision and the ramp.
Neither transmits. Run 10 also keeps a designated request queued until
a later frame. The expired request releases both provisional slots
while the later commitment remains intact. Run 11 protects the second slot with a decoded MITDMA
reservation. The broadcast waits until both slots are available. Runs
12 and 13 hold the pulse constant at about −102 dBm received power.
Changing the background from −118.94 to −110 dBm raises the sensing
threshold from −107 to −100 dBm. The first pulse blocks the slot and
the second permits transmission.

The test checks the MAC's pending equipment commitment before and after
the decision. It does not exercise simultaneous contention from all
services, threshold equality, or every procedure in Annex 7.
