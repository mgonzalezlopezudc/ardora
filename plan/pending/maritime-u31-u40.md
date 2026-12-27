# Observatory development and qualification programme

Keep the [U17–U30 controls](maritime-u17-u30.md) reproducible before
combining mechanisms. First audit the decision each peer can make, add
negative cases, run both library modes, then capture one matched failure.
Use a device specification for a sensitivity case and an independent
series for evaluation. Never infer ocean link accuracy from transport
of a temperature series.

## Starting experiments

| Package | First controlled comparison | Gate for a larger model |
|---|---|---|
| U31 | Moving versus fixed time transfer | Separate range rate and clock skew before claiming MU-Sync. |
| U32 | Listening cost and contention | Check R-MAC and UWAN-MAC state transitions against sources before comparing implementations. |
| U33 | Depth minimum and energy cost | Require fresh advertised rank or energy, duplicate suppression and no loops before VAPR or energy-aware DBR claims. |
| U34 | Doppler sensitivity | Check compression and dilation against independent references, then require recordings to calibrate a modem. |
| U35 | Cooperative position estimates | Match estimates to independent geometry, withholding insufficient or ambiguous observations. |
| U36 | Neighbour fusion during loss | Compare partitioned and connected observations with the same truth and age bound. |
| U37 | A station with multiple quantities | Preserve acquisition identity, unit and sensor provenance. Reject mismatches. |
| U38 | Docking and charging | Gate charging on contact and reconcile storage, losses and departure. |
| U39 | Management interoperability | Map local transactions to accessible normative requirements. Keep unsupported objects explicit. |
| U40 | Scale the observatory | Compare offered and accepted samples under a fixed per-node load. Report congestion and coverage separately. |

Select the existing radio and observation path for packet experiments.
Offline comparisons can isolate numerical effects without inventing a
second transport model. They cannot establish control airtime or feedback
causality. Use independent run directories and retain seeds and library
hashes. See the [audit](../../audit/ocean/README.md) for completed gates.

## First results and remaining work

* **U31–U33.** The [clock, reservation and routing replays](../../showcases/oceanaccess/pilots.md)
  reduce moving clock error from 2.846 ms to 62 µs in magnitude, recover
  two colliding offers at higher receiver energy, and distinguish a sink
  rank escape from a stalled depth policy. One timestamp is reconstructed.
  Live MU-Sync, R-MAC, UWAN-MAC, VAPR and energy-aware DBR still require
  on-air control and independent protocol checks.
* **U34.** The [recorded phase check](../../audit/ocean/modems.md)
  failed in 26 later Red 1 windows. Evaluate shorter tracking intervals
  on fresh records before using the correction in a receiver.
* **U35–U37.** [Buoy geometry, neighbor replay and two new units](../../showcases/livingocean/PROGRAMME.md)
  exercise ambiguity, age and wrong-port rejection. Add moving anchors,
  wireless neighbor traffic and simultaneous instrument channels next.
* **U38.** The [docking trials](../../showcases/oceantransfer/README.md#how-much-berth-time-buys-a-survey)
  separate 4.85 s and 4.86 s contact limits. Replace ideal contact and
  charging parameters with measured curves before estimating endurance.
* **U39.** The [CoAP adapter](../../showcases/livingocean/management.md)
  replays selected requests. Object definitions, network transactions
  and ISO conformance remain open.
* **U40.** The [array comparison](../../showcases/livingocean/PROGRAMME.md)
  checks all 192 transmissions at 48 stations for both distinct and
  overlapping slots. Vary density and randomize starts before estimating
  deployment capacity.
