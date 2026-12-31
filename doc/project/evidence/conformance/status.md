# ARDORA conformance by profile

The [campaign](../../audit/campaign/README.md) contains **4,663 decisions**. Each appears once, including entries that cite several [editions](../standard/index.md). Counts describe the selected register. Different projects use different units, so these totals cannot measure relative compliance.

| Dimension | Register counts |
| --- | --- |
| Applicability | conditional 1,469 · informative 359 · outside 722 · selected 2,091 · undetermined 22 |
| Sources | pinned 4,663 |
| Evidence | none 2,572 · observation 918 · related 1,173 |
| Execution | recorded 918 · unlinked 3,745 |
| Verdict | partial 100 · unassessed 3,745 · verified 818 |

A recorded execution means the campaign links the decision to an observation. A mapped decision can still await review. Related checks alone supply no verdict.

Selected means the register addresses that behavior within its stated scope. A pin identifies the archived edition. Unlinked means this report has no matching run record. Missing denotes an absent or unexposed capability. Unassessed preserves an open verdict, including rows outside the selected profile.

## Verification depth

| Profile | Scope | Target | Achieved |
| --- | --- | --- | --- |
| [AIS](depth.md#ais) | Class A synchronization and shore slot reservations | dynamics | survey |
| [VDES ASM](depth.md#vdes-asm) | Ship broadcast access under load | dynamics | survey |
| [VDE-TER](depth.md#vde-ter) | Ship and shore simplex access and renewal | dynamics | survey |
| [VDE-SAT](depth.md#vde-sat) | Addressed transfers under loss and coordinated grants | edge | survey |
| [JANUS](depth.md#janus) | Band A version 4 baseline coding and contention | dynamics | survey |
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
| ais | 2012 | 839 | 245 | conditional / conditional 541 · informative / informative 115 · mapped / partial 61 · mapped / pending review 594 · mapped / verified 184 · outside / outside profile 509 · review / pending review 1 · unresolved / source question 7 |
| bpv7 | 355 | 211 | 194 | conditional / conditional 90 · informative / informative 23 · mapped / partial 16 · mapped / pending review 17 · mapped / verified 178 · outside / outside profile 31 |
| janus | 271 | 205 | 78 | conditional / conditional 53 · informative / informative 7 · mapped / partial 5 · mapped / pending review 127 · mapped / verified 73 · outside / outside profile 3 · unresolved / source question 3 |
| msc593 | 2 | 2 | 2 | mapped / partial 2 |
| rfc9172 | 15 | 10 | 10 | mapped / verified 10 · outside / outside profile 5 |
| rfc9173 | 10 | 10 | 5 | mapped / partial 5 · mapped / pending review 5 |
| rfc9713 | 4 | 4 | 4 | mapped / verified 4 |
| rfc9758 | 13 | 10 | 7 | conditional / conditional 3 · mapped / pending review 3 · mapped / verified 7 |
| rr18 | 2 | 2 | 2 | mapped / verified 2 |
| tcpcl | 301 | 138 | 109 | conditional / conditional 100 · informative / informative 33 · mapped / partial 3 · mapped / pending review 29 · mapped / verified 106 · outside / outside profile 29 · unresolved / source question 1 |
| vdes | 1678 | 660 | 262 | conditional / conditional 682 · informative / informative 181 · mapped / partial 8 · mapped / pending review 398 · mapped / verified 254 · outside / outside profile 145 · review / pending review 1 · unresolved / source question 9 |

## Reproduce

From the project checkout, use the shared tool to check this summary and export one row per register entry into a new CSV. The command uses local evidence without starting a simulation. Refresh this page with `--write` after reviewing changes.

```sh
../standards-tools/bin/standards-conformance . --export out/conformance-register.csv
```
