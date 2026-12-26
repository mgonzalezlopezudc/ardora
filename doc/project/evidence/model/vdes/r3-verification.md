# Satellite VDES research workloads

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES model coverage](coverage.md)

Turn on VDE data traffic and shore receives one more AIS report. Did the
ships send more? In this seed the ships sent 54 reports either way. Compare
the receive logs before drawing any conclusion about coexistence.

The integrated comparison uses three vessels and one shore station. The
control disables all three VDE application send times and keeps AIS, ASM,
discovery and geometry unchanged. All examples use seed set 1 and the same
prescribed Earth-centred, Earth-fixed (ECEF) satellite track.
`VdeSatAccess` runs for 190 seconds. The assigned, shared-band and
integrated cases run for 240 seconds.

## Application and RF results

The byte counts cover VDE application submissions, each with one
recipient. Both delays start at submission. Access delay ends with the
start of the first data burst, after any control messages. Delivery delay
ends at the first correct receive indication. Count each transmitted #12
burst as a grant. For retries, count repeated data fragments and exclude
repeated grants and pages.

| Configuration | VDE offered and delivered bytes | Delivered/submitted | First-data access delays (s) | Delivery delays (s) | Goodput (bit/s) | Satellite grants | Satellite fragment retries |
|---|---:|---:|---|---|---:|---:|---:|
| VdeSatAccess | 16 / 16 | 2 / 2 | 12.800, 16.398 | 12.927, 16.792 | 0.67 | 0 | 0 |
| VdeSatDataTransfer | 3,700 / 3,700 | 2 / 2 | 30.400, 38.798 | 30.954, 101.192 | 123.33 | 5 | 0 |
| TerrestrialSatelliteSharing | 1,814 / 1,814 | 3 / 3 | 13.200, 25.598, 0.107 | 13.327, 27.992, 0.133 | 60.47 | 1 | 0 |
| IntegratedVdes with data | 1,814 / 1,814 | 3 / 3 | 6.400, 39.798, 0.707 | 6.527, 82.992, 0.733 | 60.47 | 3 | 1 |
| IntegratedVdes control | 0 / 0 | 0 / 0 | — | — | 0 | 0 | 0 |

Both acknowledged requests succeeded in each satellite-only run. In the
shared and integrated data runs, both satellite requests succeeded and the
unacknowledged terrestrial request completed when transmission ended.
Every request had a recorded outcome before its run ended.

In the allocated pair-A run, the ship sent #20 at 76.800 seconds and
received #12 at 81.992 seconds. It began sending uplink data at 94.400
seconds. For the downlink, paging started at 122.398 seconds. Transmission
of #21 began at 136.800 seconds, the first grant at 141.598 seconds and
the first data fragment at 144.798 seconds.

For vessel 1, measure the total time that signals reached its satellite
receivers in each band. Clip arrivals to the observation window, remove
duplicate transmission IDs and count overlapping time only once. The
integrated data run gave 11.750 seconds on pair A and 4.784 seconds on
pair C. The control gave 9.792 seconds on pair A. The shared-band example
gave 8.617 seconds on pair A and 2.392 seconds on pair C.

The integrated data and control cases each recorded 93 AIS reports transmitted, including 54 from the three ships. Shore received 52 reports with data enabled and 51 in the control. Both runs retained the ASM send and recorded zero late-priority conflicts. These are observations from one seed.

## Scalability

Each case runs for 130 simulated seconds with scalar recording enabled.
The application offers one short message. In the churn cases, vessel 1
stops at 75 seconds and restarts at 87 seconds.

The release runs used an Intel Core i7-4790 host with eight logical CPUs.
Other verification jobs ran at the same time. Wall time includes the
launcher and network setup. GNU time reported peak resident memory (RSS).
The event totals and remaining scheduled events come from the final
Cmdenv counters.

| Vessels | Churn | Events | Final scheduled events | Wall time (s) | Peak RSS (MiB) |
|---:|---|---:|---:|---:|---:|
| 10 | No | 3,083 | 13 | 1.12 | 109.7 |
| 10 | Yes | 3,066 | 13 | 1.27 | 109.8 |
| 100 | No | 18,293 | 103 | 3.66 | 138.5 |
| 100 | Yes | 18,276 | 103 | 3.39 | 138.5 |
| 1,000 | No | 170,393 | 1,003 | 56.73 | 433.2 |
| 1,000 | Yes | 170,376 | 1,003 | 55.08 | 431.8 |

Each run includes discovery and one short transfer. The churn runs also
include the cost of stopping and restarting a vessel. Both 1,000-vessel
runs ended with 51,018 messages present and 1,003 scheduled. To measure
how much state accumulates per peer or session, use a longer workload.

## PHY assumptions

The mode arithmetic comes from the decoded information sizes and symbol counts in Tables 9–11. The verification fixtures check exact packet content and RF duration separately.

| Link ID | Information bytes | Reserved slots | RF duration (s) |
|---:|---:|---:|---:|
| 20 | 12 | 5 | 263 / 2100 |
| 21 | 92 | 1 | 627 / 33600 |
| 25 | 597 | 90 | 10046 / 4200 |
| 28 | 2,640 | 90 | 86112 / 36000 |
| 32 | 39 | 15 | 1645 / 4200 |

Pair A uses 50 kHz bands. Pair C uses 100 kHz on downlink and 50 kHz on uplink. Reception uses a functional 6 dB mean-SNIR threshold. The paired interference fixture checks modeled exact-band loss and recovery. Calibration for maritime error rates and partial-band interference remains outside these measurements.

## Reproduction

These commands use the original INET fork. For standalone ARDORA, follow the
[VDES examples](../../../../../examples/vdes/README.md).

```sh
cd examples/vdes
inet --debug -u Cmdenv -f omnetpp.ini -c VdeSatAccess -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c VdeSatDataTransfer -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c TerrestrialSatelliteSharing -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c IntegratedVdes -r 0,1
inet -u Cmdenv -f omnetpp.ini -c VdesScalability -r 0,1,2,3,4,5
```

Use the application log to match submissions, deliveries and completions.
For each admitted satellite transmission, look for the message type, pair,
Link ID and end time. Allocated data entries also give the session and
fragment index. The radio reception log gives transmission IDs and arrival
intervals. Read AIS report counts and late conflicts from the scalars.

## Verification scope

The counts below describe the original INET fork. For standalone ARDORA,
see the [current fixture inventory](../../../audit/fixtures.csv) and
[review of subsequent changes](../../../../../audit/conformance-current/fixture-refresh.md).

The earlier R1 and R2 example configurations were rerun with the satellite implementation in the same model tree. `Vdes` depends on `Ais`, and the examples and protocol suites have separate dependent feature entries. The feature-off matrix uses isolated checkouts.

| OMNeT++ 6.5 build | Features | Verified result |
|---|---|---|
| Debug | AIS and VDES enabled | 155 of 155 protocol test files passed in 148.930 s. |
| Release | AIS and VDES enabled | 155 of 155 protocol test files passed in 155.527 s. |
| Debug, isolated | AIS enabled and VDES disabled | 57 of 57 AIS protocol test files passed in 86.777 s. The library exports AIS MAC symbols and excludes the ASM, VDE-TER and VDE-SAT MACs. |
| Debug, isolated | AIS and VDES disabled | Empty-network smoke run completed. The library excludes the AIS, ASM, VDE-TER and VDE-SAT MACs. |

The counts are test files. The co-site file includes all 16 service pairs under both isolation policies. The first debug attempt overlapped edits to a shared test header and encountered two compiler errors. The recorded debug and release runs used the completed fixtures.

The enabled suites used `opp_run_protocol_tests --load . -p inet --no-build -w '^tests/protocol/(vdes|ais)$'` with `-m debug` and `-m release`. The AIS-only build used the same command in debug with `-w '^tests/protocol/ais$'`. The feature-off snapshots used C21b, the final protocol implementation commit.

The source seal and commit gates passed. Scoped VDES documentation links resolved. The repository-wide documentation check reports missing standards files in other areas of the checkout. The namespace and file-stem candidates are recorded as open in the [naming ledger](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/audit/naming-exceptions.md). The historical NED parameter scan flags the C2 read of `vdesEquipment`. C2 tests `hasPar` before that read, and C4 introduces the optional node parameter.

A second audit of the published series ending at `5ea50fb955` traced the
missing declaration to C2 (`a2435ae6c`). The published head declares
`vdesEquipment` on `VdesVessel`. The finding applies to the intermediate
commit.

Individual protocol fixtures and unverified variants are tracked in the [assigned satellite sessions evidence](../../../../../tests/protocol/vdes/vde-sat-sessions.md), [shore coordination evidence](../../../../../tests/protocol/vdes/vde-ter-shore-coordination.md) and [shared resource evidence](../../../../../tests/protocol/vdes/vdes-sharing.md).

Earlier open cases are documented with the [AIS and ASM integration evidence](../../../../../tests/protocol/vdes/ais-asm-coexistence.md), [ASM scheduling and delivery evidence](../../../../../tests/protocol/vdes/asm-mitdma.md) and [terrestrial access and session evidence](../../../../../tests/protocol/vdes/vde-ter-rac.md).

## First statistical references

The combined maritime release build recorded run 0 with seed set 1 for
13 example and five showcase configurations. All 18 passed fresh
statistical comparisons against their first references. Live application
logs independently confirmed the configured payload deliveries and request
outcomes, including the interrupted controlled upload and successful
autonomous follow-up in the terrestrial coverage case.

## Fork validation

All four hosted debug protocol splits passed at `21df08015f`, including the separate uplink and downlink final-ACK timeout cases. The terrestrial follow-up exercised all five RAC tier classifications, same-shore predecessor access, and rejection of the former shore's MAC override after handoff. All three hosted release statistical splits passed on the rebased model at `5ea50fb955`.

The follow-up [satellite broadcast test](../../../../../tests/protocol/vdes/vde-sat-sessions.md) passed in debug and release. It checks expiry after loss of the final fragment or its grant and byte-exact delivery at both ships after Session ID reuse.

[Protocol run](https://github.com/mgonzalezlopezudc/inet/actions/runs/48380384271) · [Statistical run](https://github.com/mgonzalezlopezudc/inet/actions/runs/48371323920)

### AIS and ASM coexistence follow-up

The fixture changes at `7b5bac92c8` exercised the
[AIS and ASM coexistence cases](../../../../../tests/protocol/vdes/ais-asm-coexistence.md)
and both [MITDMA follow-ups](../../../../../tests/protocol/vdes/asm-mitdma.md).
The migration case uses seed set 1. The other new equipment cases use
seed set 0.

The combined debug selection accounts for all 163 test files (60 AIS and
103 VDES). The initial run passed 155 files. An overlapping focused run
removed generated work files, affecting the other eight. A sequential
rerun passed those eight and all nine equipment fixtures, with one file
in both selections. One full release run passed all 163 files in
202.651 s. The runs used OMNeT++ 6.5.0 and the existing INET libraries on
the unchanged model tree. Run from the repository root.

```sh
opp_run_protocol_tests --load . -p inet --no-build -m debug \
  -w '^tests/protocol/(ais|vdes)$' --keep-output all
opp_run_protocol_tests --load . -p inet --no-build -m debug \
  -w '^tests/protocol/(ais|vdes)$' \
  -f '(M20922Vdes(AisAdmissionState|AisAsm(CandidateRules|Noise|Priority|Restart)|AisMigrationConflict|LateAisCommitment|MitdmaTier|OwnEquipmentReception)|M20922(AsmAddressedDelivery|AsmRatdma|VdeTer(AutonomousShortData|TbbReception|AckLoss)|VdeSat(Rac|Paging)))\.test$' \
  --keep-output all
opp_run_protocol_tests --load . -p inet --no-build -m release \
  -w '^tests/protocol/(ais|vdes)$' --keep-output all
```
