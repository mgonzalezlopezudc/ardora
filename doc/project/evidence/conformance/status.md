# ARDORA conformance by profile

The [campaign](../../audit/campaign/README.md) contains **4,679 decisions**. Each appears once, including entries that cite several [editions](../standard/index.md). Counts describe the selected register. Different projects use different units, so these totals cannot measure relative compliance.

| Dimension | Register counts |
| --- | --- |
| Applicability | conditional 1,424 · informative 359 · outside 719 · selected 2,155 · undetermined 22 |
| Sources | pinned 4,679 |
| Evidence | none 2,524 · observation 1,002 · related 1,153 |
| Execution | recorded 1,002 · unlinked 3,677 |
| Verdict | partial 94 · unassessed 3,677 · verified 908 |

A recorded execution means the campaign links the decision to an observation. A mapped decision can still await review. Related checks alone supply no verdict.

Selected means the register addresses that behavior within its stated scope. A pin identifies the archived edition. Unlinked means this report has no matching run record. Missing denotes an absent or unexposed capability. Unassessed preserves an open verdict, including rows outside the selected profile.

## Verification depth

| Profile | Scope | Target | Achieved |
| --- | --- | --- | --- |
| [AIS](depth.md#ais) | Class A synchronization and shore slot reservations | dynamics | survey |
| [VDES ASM](depth.md#vdes-asm) | Ship broadcast access under load | dynamics | survey |
| [VDE-TER](depth.md#vde-ter) | Ship and shore simplex access and renewal | dynamics | survey |
| [VDE-SAT](depth.md#vde-sat) | Addressed transfers under loss and coordinated grants | edge | survey |
| [JANUS](depth.md#janus) | Band A version 4 baseline coding and contention | dynamics | core |
| [BPv7](depth.md#bpv7) | Whole bundles and fragment delivery with optional reserved report capacity | edge | survey |
| [TCPCLv4](depth.md#tcpclv4) | Fixed peer sessions with and without mutual TLS | edge | survey |

Each [declaration](depth.csv) applies only to its [documented scope](depth.md). Record the target before a pass. An achieved level requires catalog coverage and the observations specified for that level. A failing run can contribute to depth. A passing example alone cannot establish it.

| Level | Evidence needed within the declared scope |
| --- | --- |
| 1 Survey | Identify editions and map the model claims, including obsolete claims. |
| 2 Core | Catalog all mandatory normal paths and boundaries. Run each check and record a verdict. |
| 3 Edge | Cover all mandatory statements, including prohibitions, with fault and negative checks. |
| 4 Dynamics | Cover timers and control loops with explicit tolerances and appropriate measurements. |
| 5 Complete | Cover all options and states, with no unverified behavior left in scope. |

## Register breakdown

The group follows the local register. Run links count rows with at least one matching record. The last column preserves local classifications.

| Group | Rows | Selected | Run links | Local status |
| --- | ---: | ---: | ---: | --- |
| ais | 2012 | 839 | 254 | conditional / conditional 541 · informative / informative 115 · mapped / partial 61 · mapped / pending review 585 · mapped / verified 193 · outside / outside profile 509 · review / pending review 1 · unresolved / source question 7 |
| ais5 | 4 | 4 | 4 | mapped / verified 4 |
| bpv7 | 355 | 216 | 199 | conditional / conditional 88 · informative / informative 23 · mapped / partial 10 · mapped / pending review 17 · mapped / verified 189 · outside / outside profile 28 |
| channels | 1 | 1 | 1 | mapped / verified 1 |
| ieee754 | 2 | 2 | 2 | mapped / verified 2 |
| janus | 271 | 205 | 87 | conditional / conditional 53 · informative / informative 7 · mapped / partial 4 · mapped / pending review 118 · mapped / verified 83 · outside / outside profile 3 · unresolved / source question 3 |
| msc593 | 2 | 2 | 2 | mapped / partial 2 |
| rfc1122 | 2 | 2 | 2 | mapped / verified 2 |
| rfc3561 | 2 | 2 | 2 | mapped / verified 2 |
| rfc3626 | 2 | 2 | 2 | mapped / verified 2 |
| rfc791 | 1 | 1 | 1 | mapped / verified 1 |
| rfc8259 | 2 | 2 | 2 | mapped / verified 2 |
| rfc9172 | 15 | 10 | 10 | mapped / verified 10 · outside / outside profile 5 |
| rfc9173 | 10 | 10 | 5 | mapped / partial 5 · mapped / pending review 5 |
| rfc9713 | 4 | 4 | 4 | mapped / verified 4 |
| rfc9758 | 13 | 10 | 7 | conditional / conditional 3 · mapped / pending review 3 · mapped / verified 7 |
| rr18 | 2 | 2 | 2 | mapped / verified 2 |
| tcpcl | 301 | 139 | 110 | conditional / conditional 99 · informative / informative 33 · mapped / partial 3 · mapped / pending review 29 · mapped / verified 107 · outside / outside profile 29 · unresolved / source question 1 |
| vdes | 1678 | 702 | 306 | conditional / conditional 640 · informative / informative 181 · mapped / partial 9 · mapped / pending review 396 · mapped / verified 297 · outside / outside profile 145 · review / pending review 1 · unresolved / source question 9 |

## Reproduce

From the project checkout, use the shared tool to check this summary and export one row per register entry into a new CSV. The command uses local evidence without starting a simulation. Refresh this page with `--write` after reviewing changes.

```sh
../standards-tools/bin/standards-conformance . --export out/conformance-register.csv
```
