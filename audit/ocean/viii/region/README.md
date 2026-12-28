# U117: reduced regional interference and backhaul study

This experiment contains 16 districts, 512 collectors and 32,768 individually identified sensors. Each sensor offers one record in each seed's four-epoch workload. It is a reduced Python model, not an OMNeT++ simulation of 32,768 nodes; its capacities, connectivity and traffic are synthetic. Three fixed seeds generate different slot assignments. Each seed's same identified offers are reused across all four cases, and four additional epochs drain collector queues. [Inputs, outcomes, contacts, per-group capacity, summaries and manifest](.) are archived; [code and replay commands](../../../../showcases/observatoryviii/region/README.md) are standalone.

| Seed | Isolated delivered | Interference only | Shared capacity only | Both linked | Linked Jain fairness |
|---:|---:|---:|---:|---:|---:|
| 101 | 23,767 | 12,775 | 9,200 | 9,200 | 0.9940 |
| 202 | 23,766 | 12,662 | 9,200 | 9,200 | 0.9939 |
| 303 | 23,805 | 12,787 | 9,200 | 9,200 | 0.9939 |

Every denominator is 32,768 offered sensor identities per seed. Delivery here means a record passed the collector backhaul contact, not an application acknowledgment or native bundle delivery. Fairness is Jain's index over 16 district delivery counts; high fairness does not mean high delivery. Per-district counts and outcomes are in `summary.json`. The cases have the same local collisions before the additional mechanisms. For seed 101, cross-district interference causes 10,992 additional sensor-offer losses. Shared capacity alone has six queue drops and 14,561 still queued after the drain period; both mechanisms together have 3,575 still queued, with no queue drops. The backhaul is saturated in both shared cases, masking the interference effect on delivered totals at this horizon. Backlog is retained, not counted as lost or delivered. The isolated control has 9,001 local collisions and no cross interference, queue drop or residual queue for that seed.

## Workload and controls

Each district has 32 collectors, each with 64 sensors. Sensor identity is the tuple `(district, collector, sensor)`; collector is `(district, collector)`. Sensor `s` offers at epoch `s mod 4` and receives a uniformly sampled slot from 0–47 using a seeded Python random generator. Every sensor offers once. Sensor reception occurs before backhaul in each epoch, so radio receive and backhaul service do not overlap. Offers from the same collector in one slot all collide. With cross interference enabled, otherwise locally successful offers also fail if the same collector index in either adjacent numbered district has any offer in that slot. Districts 0 and 15 have one neighbor. This abstract collision rule does not model power, geometry or capture.

Each collector owns a FIFO queue of 50 records across epochs. Successful sensor offers arriving to a full queue drop. Backhaul contacts visit collectors in rotating round-robin order and serve one queued record per collector per round until the contact budget is exhausted. A delivered record is removed; all other records remain queued through the common horizon. Every serving collector has an identified contact row with epoch, district, collector, gateway and medium. The source offer, its final status and delivery epoch can be joined to that contact and the capacity ledger.

In shared cases, one gateway is shared by each consecutive group of four districts, with a 300-record contact budget per epoch. Gateway 1 is unavailable in epochs 1 and 2, when its four districts instead share a 100-record satellite contact. In isolated cases each district has its own 300-record gateway and, during the same group-1 outage epochs, its own 100-record satellite budget. For seed 101, the four isolated districts use all 400 aggregate satellite slots in each outage epoch; the shared group uses all 100. This fixes per-resource capacity while changing the number of resources: isolated has 16 budgets rather than four. Therefore the contrast measures contention and the assumed resource consolidation together; it is not a comparison at equal total provisioned capacity. There is no satellite propagation, latency, terrestrial routing, dynamic weather, cost or gateway storage. Satellite service is an immediate alternate sink only during those outages. The interference-only and shared-only ablations isolate their respective modeled effects under those assumptions.

The tests check the full identity inventory, identical paired offers, local collision invariance across backhaul cases, cross-district interference, both shared-capacity and queued outcomes, an explicit satellite outage contact, and per-group capacity reconstruction from delivered identities. They reject duplicate or missing identities, deliveries without a valid contact, invalid timestamps and altered capacity accounting. These checks exercise the reduced model and its evidence, not native radio, MAC, routing, realistic contacts or a field deployment. Three chosen seeds show sensitivity to offered slots; they do not justify a statistical generalization to real districts.

### Within-epoch order

The collector admits successful readings in ascending reception slot
order. Reversing the input file must leave every sensor outcome and
delivery epoch unchanged. In a preliminary implementation, ordering by
sensor number preserved the aggregate summaries but changed which
individual records reached shore. The archived runs use reception order.
