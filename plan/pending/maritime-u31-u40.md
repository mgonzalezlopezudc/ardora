# Observatory development and qualification programme

Keep the [U17–U30 controls](maritime-u17-u30.md) reproducible before
combining mechanisms. First audit the decision each peer can make, add
negative cases, run both library modes, then capture one matched failure.
Use a device specification for a sensitivity case and an independent
series for evaluation. Never infer ocean link accuracy from transport
of a temperature series.

The [Phase 1 stabilisation report](../../audit/ocean/stabilisation.md)
covers the review, new failure cases and verification of the pilots.

The [phase 6–10 record](../../audit/ocean/qualification-6-10.md) extends
the pilots below with review controls, protocol modules, measured-channel
replay, fleet navigation and a [30-day deployment](../../audit/ocean/deployment.md).
Use its scope limits when interpreting the later results.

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

## Results and qualification limits

* **U31–U33.** The [offline comparisons](../../showcases/oceanaccess/pilots.md)
  isolate clock, listening and routing calculations. The [live trials](../../showcases/oceanaccess/live.md)
  add clock probes, wake announcements, reservations, data acknowledgements,
  rank advertisements and battery-dependent forwarding. These are selected
  mechanisms with bounded traffic. Full protocol state machines, general
  mobility and interoperability remain open.
* **U34.** The [original phase check](../../audit/ocean/modems.md)
  failed in 26 later Red 1 windows. The [shorter tracking experiment](../../audit/ocean/physical.md)
  passed two fresh recordings. The separate synthetic waveform fit and
  radio energy integration do not establish modem performance at sea.
* **U35–U37 and U39.** The [cooperative experiments](../../showcases/cooperativesensing/README.md)
  cover a moving anchor, ambiguous geometry, neighbour interpolation during
  acoustic loss, concurrent channels, unit mismatch and a networked CoAP
  bridge. The CoAP subset does not establish ISO object conformance.
* **U38.** The [berth controls](../../showcases/oceantransfer/README.md#how-much-berth-time-buys-a-survey)
  separate 4.85 s and 4.86 s contact limits. The [observatory](../../showcases/autonomousobservatory/README.md)
  checks seven charging operating points, energy losses, departure,
  return and reserve endurance. Mechanical contact and battery chemistry
  still need independent measurements.
* **U40.** The [array comparison](../../showcases/livingocean/PROGRAMME.md)
  checks 192 transmissions at 48 stations. The [paired observatory study](../../audit/ocean/observatory.md)
  varies array size, start times and vehicle queue lifetime. The results
  depend on the surface link, offered load and time of the front.
