# Which checks support a claim?

This is a selection of checks for the [project requirements](../requirement/scope.md).
A link identifies a way to test a claim. Only the run records below report
standalone results here.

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

The original JANUS fixture completed 24 runs. This established execution
only. Replacing the departure assertion with `ASSERT(false)` in a temporary
copy still produced a pass because release builds disable assertions.
The [spectrum fixture](../../../tests/module/ImportedAcousticSpectrum_1.test) accepted
four runs and verified the expected rejection of the fifth, whose band
exceeded the input range by 1 Hz.

In the [gateway experiment](../guide/experiments.md), run 0 produced three
successful completions in each configuration. The listening sink counted
three unique records and 33 payload bytes. The unbound port produced zero
for both counts. These observations cover the chosen configurations in
release mode. They do not measure field reliability.

## Standalone JANUS checks

The [revised fixture](../../../tests/protocol/janus/scheduled-service.md#reproduce-the-standalone-checks)
passed all 24 scenarios in each mode. Debug enabled the scheduling
assertions. Release verified execution across all scenarios and explicitly
checked departures, second-packet data, outcome and outcome time in runs
1 and 6. Only debug exercised the full assertion set.

In temporary copies, changing the emergency data from 20 to 42 left the
departure times unchanged. Both builds rejected run 6. Replacing the
departure assertion with `ASSERT(false)` also failed in debug.

The checks used the model sources at `963a251aed183dcb95c18a3f8397c1fe0e3360f8`
with the corrected launcher and test runner, OMNeT++ 6.5.0 and the INET
revision above. The release libraries are listed above. The separate
debug build omitted OSG. These SHA-256 digests identify the tested files.

| File | Digest |
|---|---|
| JanusScheduledService.test | `8c10954fd30a5dbb7dbeca6b83ad2e19add5f05371fcdf40aface0ba76377b0f` |
| libARDORA_dbg.so | `e3eab041f535ae37ea73e3513872538ababb887865eb6aa0d293ca7ee5ff8666` |
| libINET_dbg.so | `c6ffaef658b8f509a536d33a127e9d33abca509c254fa4ceb7c006b5657767c9` |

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
| AIS | [M.1371-6](standard/itu-r-m1371-6/catalog.md), [sources](protocol/ais/standards.md), [coverage](model/ais/coverage.md) |
| VDES | [M.2092-2](standard/itu-r-m2092-2/catalog.md), [coverage](model/vdes/coverage.md) |
| JANUS | [ANEP-87](standard/anep87-av1/catalog.md), [checks](protocol/janus/checks.md), [coverage](model/janus/coverage.md) |
| Acoustic and optical links | [Link budget](model/acoustic/link-budget.md), [modem qualification](model/acoustic/modem-profile-qualification.md), [optical geometry](model/optical/optical-link-design.md) |
| Bundle delivery | [Fragment reassembly](protocol/bpv7/fragment-reassembly.md), [coverage](model/dtn/coverage.md) |
| Missions and gateways | [Vehicle mobility](model/acoustic/auv-mission-design.md), [gateway design](model/acoustic/heterogeneous-gateway-design.md) |

See the [project index](../README.md) for historical provenance.
