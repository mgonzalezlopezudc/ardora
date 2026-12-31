# Gateway interoperability evidence

The [new scenario](../../../../showcases/observatoryvii/gateway/README.md)
passes one observation through acoustic ingress, buoy admission, BPv7 storage,
a scheduled contact and a shore application. Three other observations exercise
UDP, terrestrial VDE and satellite VDE. The successful contact and missed-contact
control were run with the prebuilt release on 28 December 2026. All four
serialized records, including source, sequence, generation time and payload,
were checked at generation, admission, handoff and the corresponding sink.
The recorder does not expose the BP primary block in this scenario; matching
bundle identity is established separately in the gateway fixture below. A
local BP admission result is not a shore delivery report.

## Requirements and test evidence

These are study requirements and scoped test evidence, not a claim that the
listed standards are fully implemented or conformant. Links identify the actual
fixtures; the controls and observations in their descriptions are part of the
scope. See the run record below for what was executed in this session.

| Requirement | Evidence and limitation |
|---|---|
| Underwater observation and buoy-to-shore delivery | `AcousticSequence` and `AcousticMissed` check byte identity and the final sink. Source uses acoustic, not JANUS. The BP contact uses a wired UDP convergence layer. |
| Identity across BP contacts | [MarineDtnGateway.test](../../../../tests/protocol/maritime/MarineDtnGateway.test) checks original observation bytes, BP source/destination, creation, sequence and lifetime, relay bytes, duplicate suppression and a sink. Its sensor path is wired. Observation identity differs from BP identity and TCPCL transfer identity. |
| Contact, storage and deadlines | Same gateway fixture covers missing contacts, queue/store refusal and expiry; [restart fixture](../../../../tests/protocol/maritime/MarineDtnGatewayRestart.test) contrasts persistent and volatile agent storage across crashes inside one simulation. This is not power-cycle or disk durability evidence. [Scheduled routing](../../../../tests/protocol/dtn/BundleScheduledRouting.test) checks contact routing independently. |
| VDES alternate paths | New scenario selects TER and SAT in distinct windows. [MarineBearerFallback.test](../../../../tests/protocol/maritime/MarineBearerFallback.test) separately injects direct and terrestrial shore-port failures and compares UDP/DTN copies and expiry. The new SatelliteRescue and SatelliteClosed controls test same-record diversity. |
| Fragmentation and reassembly | [BundleReassembly.test](../../../../tests/protocol/dtn/BundleReassembly.test) checks out-of-order, overlap, gaps, byte reconstruction, expiry, registration and competing identities with independent vectors. No BP fragmentation occurs in the acoustic scenario. |
| BPSec | [BundleProtectedCrc.test](../../../../tests/protocol/dtn/BundleProtectedCrc.test) uses a real verifier and valid/corrupted BIB vectors, including authenticated primary and payload. The new path is not protected; this is not an end-to-end security or key-management test. |
| LTP | [BundleLtpContact.test](../../../../tests/protocol/dtn/BundleLtpContact.test) tests offer timing, gaps, Bundle Age and retention using native LTP endpoints; it does not carry the new sensor observation. |
| TCPCLv4 | [BundleTcpSession.test](../../../../tests/protocol/dtn/BundleTcpSession.test) uses actual active and passive session owners with segmentation and refusal controls plus scripted invalid peers. It is not part of the new observation path. |
| BP delivery status | [BundleDeliveryReport.test](../../../../tests/protocol/dtn/BundleDeliveryReport.test) checks reports locally and over a reverse UDP contact, including fragment subjects and timestamps. Scenario receipts are application feedback, not BP status reports. |
| Observation export | `map_receipts.py` maps captured record bytes, supplied epoch and datastream ID into candidate SensorThings properties; its checks include malformed records. It has no server, semantic property or unit registry, and does not prove conformance. |

## Standards inventory and applicability

Information below was checked against the local NATO archive and publisher
catalogues on 28 December 2026. ISO/NMEA catalogue abstracts establish the
scope and editions, not individual normative clauses; their full text was not
available for a clause-level conformance assessment.

| Standard and edition | Role and boundary |
|---|---|
| NATO ANEP-87 Edition A Version 2 (February 2024), Table I and §2.1, physical PDF pp. 16–17 | JANUS is an underwater acoustic interoperability profile, distinct from the generic acoustic model here. Publication edition and packet version are separate; A v2 specifies packet version 4, while Annex E retains version 3 formulas. A user-class assignment alone is not a cargo format. Local source: `ardora-standards/processed/nato/janus/documents/anep-87-a-v2/`. |
| ISO/IEC 30140 [part 1:2018](https://www.iso.org/standard/53260.html), [part 2:2017](https://www.iso.org/standard/68446.html), [part 3:2018](https://www.iso.org/standard/70767.html), [part 4:2018](https://www.iso.org/standard/70768.html) | Underwater network requirements, architecture, entities/interfaces and interoperability. The sensor, buoy and shore provide an illustrative architecture, not a tested ISO interface implementation. |
| [ISO/IEC 30142:2020](https://www.iso.org/standard/53262.html); [30143:2020](https://www.iso.org/standard/53263.html) | Network management requirements and underwater application-profile guidance, respectively. No management system or ISO application profile is implemented here. |
| [NMEA 0183 v4.30](https://www.nmea.org/nmea-0183.html); [NMEA 2000 v3.000 with amendments](https://www.nmea.org/nmea-2000.html) | Potential vessel-side serial and CAN-based instrument interfaces. No NMEA sentence, PGN, bus or certification is modeled by this scenario. Publisher descriptions do not supply licensed field definitions. |
| [OGC SensorThings API Part 1 Sensing 1.1, §8.2.7](https://docs.ogc.org/is/18-088/18-088.html); [SensorThings 2.0](https://www.ogc.org/announcement/sensorthings-api-version-2-0-standard/) | The mapping targets a small 1.1-style Observation creation candidate with an existing Datastream. Version 2.0 was announced in November 2026; no 2.0 mapping or server is tested. |
| [ISO 19156:2023](https://www.iso.org/standard/82463.html) | Observations, measurements and samples conceptual model, edition 2; 1.1 SensorThings refers to the earlier 2011 model. The mapping lacks the context needed to establish an OMS-complete observation. |
| [RFC 9171](https://www.rfc-editor.org/rfc/rfc9171), [9172](https://www.rfc-editor.org/rfc/rfc9172), [9173](https://www.rfc-editor.org/rfc/rfc9173), [9174](https://www.rfc-editor.org/rfc/rfc9174), [5326](https://www.rfc-editor.org/rfc/rfc5326) | BPv7, BPSec and default contexts, TCPCLv4 and LTP. Tests above cover specific profiles; no cross-implementation interoperability claim follows from them. |

## Additional integrated paths

A [source fragmentation control](bp/README.md) delivers the original 33 bytes
through four BP fragments. Separate whole-bundle arms verify the reverse
delivery report, sender retirement, expiry and disabled reporting. The
agent refuses source fragmentation when delivery retirement is requested.
The [integrity-protected path](secured/README.md) checks the original
observation bytes with BPSec configured at both agents. Each configuration
exercises a separate supported combination.

The [original packet traces](receipts/) retain simulated observation bytes
and timestamps for the four gateway runs in the main scenario.

[Six additional native convergence-layer controls](cla/README.md) deliver
the acoustic observation through either LTP or TCPCLv4, and test a contact
that opens after expiry. Each sender retains a local copy until expiry.
The expired count is one even in the four successful cases. Only the
transfer counters and sink receipt distinguish them from missed contacts.

Open questions include interruption and restart within a protected
through-path, reactive satellite retry after a confirmed failure and
interoperability with independent peers. The export has no live SensorThings
server. A future wire capture should correlate BP source, sequence and
fragment extent separately from convergence-layer transfer IDs.

## Run record

On 28 December 2026 the new `AcousticSequence` and `AcousticMissed`
configurations and mapping controls passed with the prebuilt release. The
following existing fixtures also passed in release mode: `MarineBearerFallback`,
`MarineDtnGateway`, `MarineDtnGatewayRestart`, `BundleLtpContact`,
`BundleTcpSession`, `BundleReassembly`, `BundleProtectedCrc` and
`BundleDeliveryReport`. Release mode omits OMNeT++ assertions; the fixtures
also contain explicit protocol checks.

The extended late-contact run finished at 126 seconds. Both bundle agents
at the gateway in the two runs accepted one observation each. The early
contact submitted one UDP transfer and the late contact submitted zero.
With a failed terrestrial bridge, the separate `SatelliteRescue` run
submitted the second copy on satellite at 64.000001 s and delivered the
original bytes at 96.420669 s. Closing satellite left zero receipts.
This selection happens before the first copy's timeout.
