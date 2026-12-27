# Underwater sensing and communications, phases 6–10

The new experiments address three different decisions. Use the protocol
fixtures to study which messages a peer can act on, measured channel
replay to examine the receiver abstraction, and the fleet study to compare
month-long operational policies. The fleet model deliberately aggregates
link service. The [deployment results](deployment.md) cannot establish
the throughput or reliability of the packet protocols.

## Phase 6. Review and regression controls

The [seven hosted jobs](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52155639423)
passed for the earlier revision `e67bcc20`. Independent review of that
revision against `d8d0d3d7` found gaps in the following success criteria.
The new controls run locally over that baseline.

| Risk | Corrected experiment |
|---|---|
| A plausible CoAP reply could acknowledge the wrong GET. | [NetworkManagement and MismatchedRead](../../showcases/cooperativesensing/README.md#coap-across-wired-and-acoustic-links) enforce the pending message ID and token. Swapping the two complete GET identities leaves only responses 2 and 3. The fault injector requires the exact scripted two-byte token before writing it. |
| A stale route could have failed to form. A duplicated packet could have been lost before the relay. | [LiveStale and LiveDuplicate](../../showcases/oceanaccess/live.md) demonstrate ranks 3, 2, 1, 0 before expiry and incoming IDs 1, 1, 2 versus outgoing 1, 2. LiveLost verifies both responses arrived before application filtering. |
| An estimate one unit too high could pass an absolute error check. | [Loss](../../showcases/cooperativesensing/check.py) now distinguishes the 15 and 25 outer-station interpolation from 16 and 26 with all three stations. |
| A nonfinite battery trace could evade the energy comparison. | [Waveform controls](../../showcases/acousticmodems/calibration/check_waveform_negative.py) inject a NaN and require rejection. The reducer checks timestamps and power and storage samples before integration. |
| Wrong randomized front times might agree across both policies. | The [smaller observatory](../../showcases/autonomousobservatory/check.py) reconstructs the schedule from each seed. The new [fleet checker](../../showcases/observatoryfleet/check.py) also verifies possible hot acquisition and delivery times. |

The historical [hardware inventory](../../doc/project/evidence/model/acoustic/measured-link-source-qualification.md#micromodem-switching-evidence)
identifies a WHOI assembly. The drawing could not be retrieved again during
this review. The UWAN and fleet experiments use explicit scenario loads.
They do not validate device power against those historical figures.

## Phase 7. Protocol experiments

| Component and source mapping | Observable result | Scope |
|---|---|---|
| [MU-Sync](../../showcases/oceanaccess/musync.md) | Two regression passes, nonzero reply delay, frequency adjustment, expiry and recovery on two levels of INET clocks. | Configured hierarchy, simulation-time scheduling and a residual gate. |
| [R-MAC](../../showcases/rmac/README.md) | A native INET MAC measures delay, learns listen windows, protects receptions, handles contention and requests missing data again. A lost middle frame gives bitmap 5 then 1. | Stationary setup, private framing and bounded retries. |
| [UWAN-MAC](../../showcases/oceanmac/README.md) | Schedule learning, newcomer announcement, recovery, removal, guard deferral and energy integration across real radio states. | UDP overlay with independent constant clock errors. The configured MAC still arbitrates actual access. |
| [VAPR and energy-aware DBR](../../showcases/oceanrouting/README.md) | Relays escape a depth minimum, respond to departures and arrivals, suppress duplicates and change priority with stored energy. Binary input survives three hops. | UDP overlays with explicit candidates, idealized geometry and a common reception probability. |

These research implementations use the papers linked in each experiment
to identify the mechanism under test. They do not establish full paper
equivalence, interoperability with other implementations or compliance
with an external wire standard.

## Phase 8. Propagation and power

[Measured replay](../../showcases/oceanphysics/README.md) loads attributed
Red 2 and Blue 1 channel excerpts into the dimensional acoustic medium.
The optional runtime phase correction estimates a rate from the preceding
window. Seven cases check 700 arrival times, signal-to-noise-and-interference
ratios, receiver table decisions and range counters. The two measured
comparisons changed mean signal quality slightly. Both Red cases had 46
failed decisions in 100 and both Blue cases had eight. A synthetic
predictable ramp and an unexpected ramp separate tracking from hindsight.

The recorded quantities are channel estimates. Phase correction changes
effective power and the multipath model adds delayed powers. The reception
curve comes from [synthetic waveform calibration](physical.md#waveform-fitted-synthetic-modem-profile-and-simulator-replay)
with a separate holdout. A measured modem error table still needs an
[eligible attempt inventory](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md).
The [fleet energy model](deployment.md#model-and-boundaries) separately
checks propulsion, sensing, standby, radio draws, source power, taper and
storage limits. It uses two published transfer-efficiency points and
scenario-specific loads.

## Phases 9 and 10. Fleet and study

The [observatory walkthrough](../../showcases/observatoryfleet/doc/index.rst)
shows dispatch, cooperative ranging, shared charging and backup service.
The [study](deployment.md) records assumptions, controls, paired differences
and limits. Review caught an endpoint acquisition and a conservation gap
in the low-power control. The corrected checks require all collected records
to be reconciled at shore or as explicit drops, and book a failed visit
only on return. The dashboard compares all policies at each of three sizes
and eight matched seeds.

## Verification

Run the following from the repository root with stock INET and both ARDORA
libraries built. Use fresh paths. The underwater campaign checks the case
inventory and records the input and library hashes in each environment file.

```sh
source ./setenv
for mode in release debug; do
    uv run --python 3.14 --with numpy==2.5.5 --with scipy==1.18.1 python \
        tests/maritime/maritime.py ocean --jobs 2 --mode "$mode" --output "/tmp/ocean-$mode"
    python3 tests/validation/check_replay_bounds.py --mode "$mode" \
        --physics "/tmp/ocean-$mode/ocean/oceanphysics" --output "/tmp/ocean-bounds-$mode"
    MODE="$mode" tests/run-test tests/protocol/oceanaccess/OceanAccess.test \
        tests/protocol/oceanaccess/OceanControl.test tests/module/AcousticModemEnergyProfile_1.test
done
diff -u /tmp/ocean-release/ocean.json /tmp/ocean-debug/ocean.json
```

The campaign includes the nine fleet controls. Use the [full study commands](../../showcases/observatoryfleet/README.md)
for the remaining 69 deployments. Both Fusion Qtenv videos were decoded to
completion. The offline dashboard was exercised in Chromium across all
216 combinations of outcome, size and seed selection.


## Local evidence, 27 December 2026

OMNeT++ 6.5.0, stock INET d32fbda9, Python 3.14.4, NumPy 2.5.5 and
SciPy 1.18.1 were used over the working tree based on e67bcc20. The fleet
study tables matched byte for byte in release and debug, including the 48
paired comparisons. The [archive tests](../../tests/validation/test_observatoryfleet.py)
recompute each contrast from the saved trial rows and rebuild the dashboard.
Both extracted channel files matched the repository excerpts byte for byte
with h5py 3.16.0. All nine invalid channel inputs failed for the specified
reason in each build. Both builds passed the three native fixtures above.

The simulator reports unused inherited settings for some configurations.
For example, the replay explicitly sets both transducers to −10 m, which
supersedes the common 0 m default. Both relay lifetime comparisons start
at 0.35 J per relay, superseding the unequal capacities in EnergyCandidates.
The CoAP bridge replaces the scripted command application. Its inherited
command list is inactive. These changes are intentional.

| Local library | SHA-256 |
|---|---|
| ARDORA release | `f7ae8e5cae107688da176c20ef29e32b256c5718bc3076a07e75c4efcf2fa771` |
| INET release | `76cbf367743add7235d478be1ed9100823f858a4a85767fa0ca7defb03ca420b` |
| ARDORA debug | `7246f5e389a74c78874024cfc9318a76b73a7b5627f9c1aec6c30b75bbc831f6` |
| INET debug | `6661c26fa84b4c234c9d05fd2220ac7faf971e6059681c93076fc6f9b830bb2e` |

Both full local ocean campaigns completed. Each verified 271 input digests
and its loaded ARDORA and INET libraries. The two `ocean.json` summaries
matched byte for byte with SHA-256
`b5e2f87293d516654e0347dbcdaeaf3b62bc7404d729e2d8fa833aeb47d31505`.
Removing each of the 56 new suite cases and 10 sensing cases in turn from
a copy of the report caused 66 inventory rejections. Project, standards,
model and manual checks passed, as did the HTML preview. The hosted run
linked above predates these changes.
