# Which checks support a claim?

A test passes. Which part of the requirement can you now defend? Pick the
observation that would have changed if the model were wrong, then follow it
to a check in the table.

Use these checks to test selected [project requirements](../requirement/scope.md).
For results from standalone ARDORA, see the run records after the table.
A link to a fixture alone tells you how to test the claim.

| Requirement | Observable and control | Evidence |
|---|---|---|
| R-Composition | Load the separate libraries and send three datagrams to the buoy | [First delivery](../../../README.md#confirm-the-first-delivery) |
| R-Protocol | Observe the JANUS follow-up and cancellation at the sender | [Sender scenarios](../../../tests/protocol/janus/scheduled-service.md) and [fixture](../../../tests/protocol/janus/JanusScheduledService.test) |
| R-Physics | Compare imported spectral gain and reject a band outside the data | [Spectrum fixture](../../../tests/module/ImportedAcousticSpectrum_1.test) and [channel assumptions](model/acoustic/imported-channel-runtime.md) |
| R-Delivery | Keep successful transfers while changing the destination port | [Paired configurations](../../../showcases/maritimegatewayvde/surface-observatory.ini) and [protocol test](../../../tests/protocol/maritime/MarineVdeTerGateway.test) |
| R-Information | Compare fleet commitments before and after recovering a lost round | [Fleet checker](../../../showcases/maritimecooperation/check_cooperation.py). Inspect controller inputs separately to rule out access to hidden state. |
| R-Reproduction | Repeat matched runs and compare their inputs and observations | [Runner](../../../tests/maritime/README.md) and [evidence checks](../../../tests/maritime/evidence.py) |

## Standalone release observations

The ARDORA model and fixture sources at `035647875819b18da3584288d4fda5bb0c8a4e77`
ran with OMNeT++ 6.5.0 and an OSG-enabled INET build. The tracked upstream
source files under `src` matched `fc85ff93b4e1494ed26a991b52deb6c7ee2b463c`.
The prebuilt libraries were identified by SHA-256.

| Library | Digest |
|---|---|
| libARDORA.so | `ec6476fbb768db477d8168af1da932f77a37bb580399423c9967445325a45547` |
| libINET.so | `6d886b919dd28a7d0c8e5b2a2ee08fa3d2a65830376231143f77a0e83cba2de0` |

The [spectrum fixture](../../../tests/module/ImportedAcousticSpectrum_1.test) accepted
four runs and verified the expected rejection of the fifth, whose band
exceeded the input range by 1 Hz.

In the [gateway experiment](../guide/experiments.md), run 0 produced three
successful completions in each configuration. The listening sink counted
three unique records and 33 payload bytes. The unbound port produced zero
for both counts. These observations cover the chosen configurations in
release mode. They do not measure field reliability.

## Standalone JANUS checks

The [single-repeat fixture](../../../tests/protocol/janus/scheduled-service.md#reproduce-the-standalone-checks) passed all 27 scenarios in debug and release. Both modes check departure time, packet identity and terminal outcome. The [JANUS verification record](model/janus/results.md) gives the build and scope.

## Gateway event order

Repeating the [gateway comparison](../guide/experiments.md) with event
logging in both builds gave three base station handoffs and three ship
confirmations per configuration. Only the listening port delivered the
three records. In release run 0 of `ObservatoryVdeTer`, the first handoff
occurred at 12.825834 s, the sink received the record at 12.825853 s and
the ship received confirmation at 13.465834 s, rounded to microseconds.
The [two paths](../design/architecture.md) share the radio reception.
The base station can acknowledge it independently of the UDP outcome.

## Locate the underlying records

| Area | Records |
|---|---|
| AIS | [M.1371-6](standard/itu/r-m1371-6/catalog.md), [sources](protocol/ais/standards.md), [coverage](model/ais/coverage.md) |
| VDES | [M.2092-2](standard/itu/r-m2092-2/catalog.md), [coverage](model/vdes/coverage.md) |
| JANUS | [ANEP-87 A v2](standard/nato/anep-87-a-v2/catalog.md), [checks](protocol/janus/checks.md), [coverage](model/janus/coverage.md) |
| Acoustic and optical links | [Link budget](model/acoustic/link-budget.md), [modem qualification](model/acoustic/modem-profile-qualification.md), [optical geometry](model/optical/optical-link-design.md) |
| Bundle delivery | [Fragment reassembly](protocol/bpv7/fragment-reassembly.md), [coverage](model/dtn/coverage.md) |
| Missions and gateways | [Vehicle mobility](model/acoustic/auv-mission-design.md), [gateway design](model/acoustic/heterogeneous-gateway-design.md) |

See the [project index](../README.md) for historical provenance.
