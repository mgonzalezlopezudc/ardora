# Observatory III qualification record

**The 512-site deployment completed, but neither the reduced model nor
field performance is qualified.** On seed 77, the fleet returned from
all 1,920 tasks and delivered 143,481 of 143,918 generated readings.
Fresh coverage was 58.5%. Energy depletion and the long interval between
collections matter even when delivery succeeds. The minimum separation
between point tracks was 0.042 m. This is a feasibility demonstration
of the simulation, with no collision avoidance or claim of safe navigation.

Use the [reproduction commands and workload definition](../../../showcases/observatoryiii/README.md),
the [offline walkthrough](../../../showcases/observatoryiii/doc/index.rst)
and the [original plan](../../../plan/pending/maritime-u41-u50.md) together.
The archive separates measured inputs, simulated outcomes and statistical
qualification. All verification was local. No hosted result, publication
or external modem interoperability is claimed.

## What passed and what remains open

| Work | Evidence and scope |
|---|---|
| U41 | [13 INET paths](evidence/path.json) with [timed packet traces](evidence/path.log.gz). Fixed, moving and retry controls check independent bytes. Closing the data or receipt contact exactly at completion rejects that transfer. The fixed service calculation matches the packet times to integer nanoseconds and three acoustic transmissions cost 15.6 mJ at the reference 0.5 W. The historical four-sector fleet retains its own batch path. |
| U42 | [Native matrix](evidence/native.json) covers both MACs and both forwarding policies, 41 completed runs and five expected initialization refusals. [Protocol boundaries](../../../showcases/nativeocean/README.md) include a continuous-listen, single-frame R-MAC profile. |
| U43 | [Environment controls](evidence/channel.json) cover 120 withheld spatial queries, maximum delay error 0.168 ms. June 1990 gauge anomalies differ by 38.54 mm RMS between A Coruña and withheld Vigo. These gauge measurements cannot validate simulated temperature or modem behavior. |
| U44 | The synthetic receiver uses 9,600 waveform holdout frames. The controlled velocity perturbation of measured replay is a separate experiment. No complete, matched and independently grouped field outcome set qualified for fitting. Dock and vehicle accounting passed conservation and deliberate imbalance checks. |
| U45–U46 | [13 navigation cases](evidence/navigation.json) cover synthetic range packets, noisy fixes, outages, ambiguity and recovery. Noisy horizontal/vertical position estimation on the configured track gave a 0.128 m 95th-percentile position error and 96.1% empirical coverage. Recovery took 1.02 s. These results concern one level, yaw-only trajectory and seed. Short and ultra-short baseline controls are analytic. |
| U47 | [Eight-vehicle native auction](../../../showcases/nativeocean/README.md#eight-vehicles-one-authority) tests lost awards, missing participants, competing claims and stale completions. The multi-task campaign uses the same bid ordering and lease rules with serialized control packets and scheduled service. |
| U48 | [20 controls](evidence/controls.csv) include a stalled berth, lost release, navigation refusal, interrupted power, no-event day and complete blackout. An independent occupancy observation blocks a second approach after expiry. |
| U49 | [Gateway identity controls](evidence/gateway.json) exercise epoch overlap, late replies and atomic batch conflicts. The [full-scale handover](evidence/replay.csv) reassembled 32 bundles from 96 Link ID 17 frames. The main fault schedule blocks both terrestrial bearers together. Satellite delivered 1,779 bundles through ground relay in that run. |
| U50 | [Scale](evidence/scale.csv), [cost](evidence/scale.cost.csv), [held-out outcomes](evidence/holdout.csv) and [all 78 contrasts](evidence/intervals.csv) reproduced in a second output tree. No supported stochastic equivalence or policy ranking resulted. |

The large network transmits actual observation bytes in OMNeT++ packets.
It uses link service abstractions for timing. The native radio experiments,
motion tracker, inertial estimator and actual VDE gateway tests are separate
controls. In the large model, offload alignment and obstruction follow a
schedule, the position solver uses fresh synthetic measurements, and the
terrestrial frames use the native codec over scheduled slots. It does not
run a full native MAC, routing and navigation stack at every endpoint.

## Thirty days off A Coruña

The [12 scale runs](evidence/scale.expected.json) cover 32, 128, 256 and
512 instruments at one hour, one day and 30 days. Each run was limited
to 180 seconds, 1 GiB resident memory and 16 MiB output. The archived
512-site month took 2.63 s wall time, peaked at 179,296 KiB and wrote
57,674 bytes of bounded results. Wall time includes process startup on
a shared machine. Use the costs to budget reruns, not to predict radio
throughput.

Of 426,156 packet attempts, 370,747 arrived successfully and 55,409 failed.
At cutoff none were in flight. Of the generated observations, 389 expired
and 48 were pending. These counts refer to different units. An observation
can travel in more than one attempt and a packet can carry several readings.
Both gateways saw 960 returns. The two docks started 936 and 960 charges.
The failed charger led to 24 bounded aborts. The simulated fleet incurred
no reserve violations. Power accounting includes refused input at full
storage, so reducing the charging window could change the energy result.

The first instrument depleted at 2,135,261.513 s. A total of 477 depleted
by cutoff. Of 1,105,920 site-time cells, 646,963 were fresh. Full-grid
temperature RMSE was 1.807 °C, versus 1.808 °C on observed cells. Shore
detected 29 of 30 episodes with mean conditional latency 5,394 s and
14 additional warnings. The [failure walkthrough](../../../showcases/observatoryiii/doc/index.rst)
uses shorter traces to inspect the detector, custody and dock interlocks.

## Policy and model comparison

The population varies deployment seed, including event onset, instrument
energy, measurement noise, failed participant and indexed erasures. It
keeps the environmental grid, fault windows and route within each stage
fixed. Before the final comparison we discarded two pilot designs after
correcting standby timing, approach geometry and VDE frame sizes.
The [final design](../../../showcases/observatoryiii/design.json) uses new
held-out seeds 500–529, a different route and higher load.

Four [training runs](evidence/fit.csv) with 32 sites estimate a marginal
2.704% erasure probability and 12.624 ms propagation time including retry
opportunities. The 1.6 s reservations eliminate modeled contention.
Serialization and power are structural constraints. The fitted added
overhead is zero and energy factor is one to rounding. These coefficients
are specific to scheduled polling. Reduced runs still execute control,
offload and backhaul. The fixed-route replay matched offers, trajectories
and independently reconstructed freshness. One additional packet-model
retry cost 0.025 J at the transmitting instrument.

Twenty [development blocks](evidence/development.csv) with 48 sites informed
[projected standard errors](evidence/precision.json) at the planned minimum
of 30 confirmation blocks. All 420 held-out runs used two AUVs, 64 sites,
two charging stations and two gateways for 30 days. The following are
descriptive packet means across those 30 blocks. Each column weights
deployments equally.

| Assignment and sampling | Recall | Delivery | Fresh | Depleted | RMSE °C | J per delivery |
|---|---:|---:|---:|---:|---:|---:|
| Fixed periodic | 33.0% | 96.8% | 87.3% | 40.9% | 1.093 | 1770 |
| Fixed threshold | 95.8% | 96.4% | 58.0% | 87.2% | 1.704 | 1476 |
| Fixed energy-aware | 95.7% | 96.4% | 58.8% | 86.0% | 1.646 | 1571 |
| Central recovery threshold | 97.0% | 99.7% | 63.5% | 88.6% | 1.752 | 1580 |
| Auction periodic | 33.1% | 100.0% | 93.4% | 42.8% | 1.113 | 1896 |
| Auction threshold | 97.0% | 99.7% | 63.5% | 88.6% | 1.752 | 1580 |
| Auction energy-aware | 96.9% | 99.8% | 64.3% | 87.1% | 1.688 | 1681 |

The rounded 100.0% is 99.98% before rounding. Fixed policies completed
90% of tasks, recovery policies 100%. The centralized and auction
threshold means agree at this precision. A two-vehicle study cannot
settle how often their rankings would diverge in larger fleets.

The bootstrap resamples whole deployments jointly, seed 481510,
312,000 draws and tail probability 0.025/78. The family has 42 model
comparisons and 36 within-model policy contrasts. Screening requires
nonzero variance, at least five nonzero differences and 95% coverage
in each synthetic experiment. With perfectly correlated columns sharing
one shock, the [1,000-trial checks](evidence/coverage.json) achieved
99.6% coverage under Gaussian variation and only **46.4% under a 2%
outage probability**. A block sample often contains no rare events.
Consequently 24 contrasts were inconclusive for zero variance, four for
sparsity and 50 for inadequate coverage. Intervals shown for the last
group are diagnostic only. All 18 paired rankings remain open. No overall
objective was defined.

## Restore the starting snapshot

The [earlier environment](../qualification-6-10.md) records the baseline
library hashes. The local base was `45fba81587e7952132b99977df7ef16cedce3860`
with an additional tracked patch and 59 untracked inputs. Reconstruct in
a **new directory** from the repository root. The restoration patch recovers
the five original untracked files changed by this programme.

```bash
base=$(mktemp -d)
record="$PWD/audit/ocean/iii/baseline"
git archive 45fba81587e7952132b99977df7ef16cedce3860 | tar xf - -C "$base"
gzip -dc "$record/tracked.patch.gz" | (cd "$base" && git apply -)
cut -c67- "$record/inputs.sha256" | tar cf - -T - | tar xf - -C "$base"
gzip -dc "$record/restore.patch.gz" | (cd "$base" && git apply -)
(cd "$base" && sha256sum -c "$record/inputs.sha256")
```

All 59 hashes passed reconstruction. Before and after extracting the common
environment, each build reproduced all 78 phase 10 deployments. Trials,
paired differences and controls matched the [historical archive](../deployment/)
byte for byte. The new study used Linux x86-64, OMNeT++ 6.5.0, stock INET
d32fbda9, Python 3.14.4 and NumPy 2.5.5. [Input hashes](evidence/inputs.json)
identify the release build. The [debug manifest](evidence/debug-inputs.json) identifies the companion build.

Timing, memory, process metadata and local
library fingerprints can differ across machines. The checker compares
simulation tables to absolute or relative tolerance 1e-12 and verifies
the complete scheduled inventory, all decision labels and the offline
explorer.

## Phase 16 regression

The original archive records the pre-review build. The follow-up
[release](evidence/review-release.json) and [debug](evidence/review-debug.json)
manifests record the inputs at launch for the acknowledgment correction
and paired zero-delivery check. A release relink adding the independent
native contact fixture occurred during the campaign, so the launch
fingerprint does not certify every subprocess. All 739 numerical results,
13 paths and the regenerated explorer matched the original archive.
The 20 mission controls and 13 paths matched in debug and release.

Offload now uses a monotonically increasing 64-bit transfer number per
vehicle, including retries. The request conveys it as service metadata
and the 8-byte reply carries the number. Only the matching outstanding
transfer can release cargo. Wire interoperability is outside this service
abstraction. The paired checker also retains a valid completed deployment
with no deliveries, allowing defined metrics to remain in the comparison.
