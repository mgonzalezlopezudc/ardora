# Underwater programme audit and qualification

The [Phase 1 follow-up](stabilisation.md) covers U17–U40 on top of
`d8d0d3d7`. For phases 2–5, read the [live network trials](../../showcases/oceanaccess/live.md),
[physical evidence](physical.md), [cooperative sensing trials](../../showcases/cooperativesensing/README.md)
and [integrated study](observatory.md).

For phases 6–10 see the [qualification record](qualification-6-10.md)
and [30-day fleet study](deployment.md).

For phases 11–15 see the [packet deployment and qualification decisions](iii/README.md).

For phases 16–20 see the [90-day autonomy study](iv/README.md).

For phases 21–25 see the [180-day event detection study](v/README.md).

For phases 26–30 see the [annual scarcity and detection study](vi/README.md).

[Observatory IX](ix/README.md) tests when two persistent witnesses
improve on fixed warning rules, following the [VIII storm and annual
comparisons](viii/README.md). [Observatory X](x/README.md) compares
those decisions with warnings issued as individual packets arrive.
[Observatory XI](xi/README.md) asks how many warnings can be recovered
from the same receipts by keeping earlier observations.

The [acoustic sensitivity study](acousticsensitivity/README.md)
compares independent errors with shared outages and checks the JANUS
receiver against controlled inputs. The [contact study](contactstudy/README.md)
follows one reading from the seabed through a buoy to shore, then asks
when a research vessel can replace a radio transmission.

Read the [Askö field comparison](calibration/README.md) for measured
delivery and held-out prediction errors. The [JANUS v4 acquisition
protocol](calibration/janus-field.md) specifies how to test a compatible
receiver on previously unseen deployments.

The original review below retains the earlier build hashes.

The review targets the U17–U30 worktree over a10da33c, including untracked
sources and fixtures. Compare against the [requirements and original
controls](../../plan/pending/maritime-u17-u30.md). Separate synthetic
qualification from observations of an instrument or link at sea.

## Acceptance rules fixed before reduction

* Reserve station 46012, 1–8 December 2026 UTC, for an independent
  reconstruction check. Use every even UTC hour as an anchor. Predict odd
  hours strictly between two valid anchors without seeing the withheld
  reading. Require at least 60 comparisons and mean absolute error at most
  0.15 °C. These are engineering targets for gap filling chosen before
  reduction. Report persistence on the same samples. This test is offline
  and allows a future anchor.
* For a 0.5 s sensor response, require agreement with the analytical
  exponential to 1e-9 °C. Verify per-acquisition charge against a device
  specification. For a state-power sensitivity study, integrate from actual
  transitions at both ends of a published power range. Require agreement
  of the energy difference with airtime times the change in watts within
  1e-6 J. No measured power trace is implicit.
* Keep the legacy 29-case table and require a matching record stream for
  the deterministic control runs. Investigate differences before accepting
  a baseline. No performance inference across different seeds is implied.

## Release decision by package

Use the deterministic cases to compare mechanisms. Keep empirical
modem accuracy, online protocol equivalence and calibrated mission
lifetime open. The follow-up review used OMNeT++ 6.5.0 and INET
d32fbda9. The [runner](../../tests/maritime/README.md#underwater-programme)
preserves build identity separately from data compared between modes.

| Packages | What could give a misleading result? | Evidence and scope |
|---|---|---|
| U17, U24 | Suppression can hide a change indefinitely. A missing cell can look like zero error. | [Lost and Missed](../../showcases/livingocean/README.md) separate production, admission and receipt. The buoy retains one accepted value per source, expires it from acquisition and labels an empty cache. Truth stays with the evaluator. |
| U18, U20, U21, U23 | An old release could survive a new clock fit. An unmapped timestamp could appear valid. Malformed queries could modify peer state. | [Access review](access.md) covers cancellation, timestamp validity, directed paths, stale neighbors, motion and packet validation. An unresolved grid search makes no location claim. |
| U19, U27 | A profile name could hide a different modulation. Subtraction lost tiny probabilities. An empty request could pass. | [Receiver and JANUS review](modems.md) records the metadata, numerical and wire corrections and their limits. The request selector stops before environmental response encoding. |
| U22, U25, U28 | Byte counts alone missed content errors. A damaged probe could change links. Restart traffic altered airtime. | [Transfer review](transfer.md) traces successful content, reverse traffic, restart timers and state power. The two optional MIoT applications need different source revisions. |
| U26 | A reply with a plausible opcode could acknowledge an unrelated command. | [Control correlation](../../src/ardora/applications/maritime/OceanControl.h) checks a sent transaction, operation and allowed value before loss injection or status processing. The [fixture](../../tests/unit/OceanMeasurement_1.test) includes mismatches. Reuse of a transaction with changed content remains a refusal. [CoAP replay](../../showcases/livingocean/management.md) covers a local resource mapping. |
| U29 | A vector of CF missing-value markers could cause an ambiguous comparison. | [Field tests](../../showcases/livingocean/test_field.py) cover missing coordinates and samples. Membership tests reject any listed marker. [Oxygen tests](../../showcases/livingocean/quality.md) distinguish absent records and suspect values. |
| U30 | A passing delivery total could hide changed sample identity, timing or coverage. | The original 29 rows and five complete event streams are checked against fixed baselines. Both on-air intervals and application submissions are checked in the [scale trial](../../showcases/livingocean/PROGRAMME.md). |

### Ownership and reuse

The sensor delegates observation framing to the existing marine source.
The numeric codec maps units for both endpoints. A batch still follows
its Celsius-only contract. The estimator reads gateway signal data
synchronously and retains a timestamp and value without retaining a
borrowed packet. The access peers own their timers and socket, while
the transfer application keeps burst and repair state across exchanges.
A slot update and a repair deadline have different cancellation rules.
Sharing those timers would let one operation invalidate another.
The standard gateway, radio, clock and energy modules remain the points
where the experiments meet. Offline evaluators cannot feed truth back
into the protocol.

## Qualification outcomes

The [independent temperature series and device trials](../../showcases/livingocean/PROGRAMME.md)
met the declared criteria. The 95 withheld hours gave 0.02895 °C mean
absolute error against 0.03579 °C for persistence. The radio energy
difference was 901.344 J. Neither experiment measures acoustic packet
errors. In the [recorded Doppler comparison](modems.md), both first
seconds passed but 26 of 4,554 later Red 1 windows exceeded the rule.
The predictor stays offline. A measured receiver curve still needs a
population of transmitted frames with independently known eligibility,
successful decodes and misses. The [next programme](../../plan/pending/maritime-u31-u40.md)
lists the first pilots and remaining gates.

## Reproduction record, 27 December 2026

The release and debug `ocean.json` summaries had the same SHA-256,
`3bc7e35289268142306902aa6d8f14f6acb841ab7c4253ac5634cfb31a7ee3fb`.
The original Living Ocean table retained SHA-256
`341be1b5f472beea5e07b6937feb5477623203ccabd1c7350cbef6750f174b75`.
Appending a byte to an independent copy of each of the five CSV event
streams and the comparison table caused six separate rejections.
The paired-slot run also checks 96 failed attempts at the buoy MAC.
An inaccessible receiver with no attempts would fail that test.

| Build | ARDORA library SHA-256 | INET library SHA-256 |
|---|---|---|
| Release | `ea9bccfe19cd172c07d1a857cedfc8deae4798eb377441eecc8ec22d0ec3399c` | `76cbf367743add7235d478be1ed9100823f858a4a85767fa0ca7defb03ca420b` |
| Debug | `b9d2c60650e1f67f34ed4d627f49e03fd36e165777e904ee71bdf1842411197e` | `6661c26fa84b4c234c9d05fd2220ac7faf971e6059681c93076fc6f9b830bb2e` |

These hashes identify local builds. Compiler and installation differences
can change the binaries. The behavioral comparisons use simulation results.
