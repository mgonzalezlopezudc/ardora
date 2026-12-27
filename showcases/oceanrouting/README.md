# Opportunistic routing over acoustic UDP

`OceanRouting` is a reusable application-level overlay for experiments with
one-hop IPv4 broadcast on an INET `StandardHost`. It is not an IP routing
protocol or an interoperable implementation of either research protocol. Each
node periodically advertises its depth and actual `IEpEnergyStorage` residual
capacity. A source generates numbered samples repeatedly; relays schedule
holding timers, overhear broadcasts, and can cancel a pending forward. The
acoustic radio still decides whether each broadcast is received. In addition
to the scripted source, an application can submit an INET `Packet` as bytes
through `payloadIn` using `sendDirect`; each unique delivery appears on the
connected `payloadOut` gate. Payloads range from zero to 192 bytes.

## Run the checks

From the repository root, after building both modes:

```sh
source ./setenv
python3 showcases/oceanrouting/check.py --mode release --output /tmp/oceanroute-release
python3 showcases/oceanrouting/check.py --mode debug --output /tmp/oceanroute-debug
```

Each output must be new. It contains logs, simulator results and `results.json`
with per-node counters, candidate sets, feedback, library hash, and first
battery exhaustion times. The checks cover a downward detour around a depth
void, a depth-only failure, expired neighbors, a relay moving away and one
moving into range, swapped relay energies, overhearing, injected duplicates,
a hop limit, feedback on and off, and two-hop cluster membership. An independent probe sends 0, 7 and 192-byte
payloads through the three-hop path and checks every output byte. The two
long cases compare the same recurring offered traffic and initial capacities.
The invalid holding-time case must fail at initialization.

In one release run with seed 0, the first relay exhausted at 246.008 s with
energy-aware selection and at 206.005 s with the depth-ranked comparison.
These are single synthetic runs, not a statistically supported performance
claim. The first-death definition excludes source and sink and counts a relay
when its capacity reaches zero. `results.json` also retains delivered and
generated counts: these cases continue generating after connectivity is lost.
Their parameter choices are experimental, not claims about a deployed system.

## Mapping to the papers and scope

* [Noh et al., *VAPR: Void-Aware Pressure Routing for Underwater Sensor
  Networks*, 2013](https://ic.kaist.ac.kr/publications/papers/noh2012vapr.pdf),
  sections 4.1–4.2: sink sequence numbers, hop-based directional beacon
  selection, upward tie preference, a next-hop direction constraint, and
  depth-ranked candidate sets. A relay may move deeper before forwarding
  upward, as the valley case demonstrates. Fresh beacons carry the IDs of
  recently heard neighbors; VAPR forms and expands two-hop hearing clusters
  and selects one by expected progress. Received mobility coordinates supply
  idealized pairwise distances, and the expected-progress calculation uses
  one configured common reception probability. This is a geometry-assisted
  approximation to the paper's measured pairwise ranges and link estimates.
  The physical channel can contradict the configured range or probability,
  so a candidate set does not guarantee mutual reception. Explicit candidate
  IDs replace the paper's Bloom filter. Periodic beacon slots are deterministic
  rather than randomized. Sequence state expires, and a hop budget plus a
  bounded duplicate cache limit loops; these are not a proof of VAPR's mobile
  loop-freedom conditions. Sinks are assumed to use synchronized sequence
  numbers. There is no global localization or VAPR conformance claim.
* [Wahid and Kim, *An Energy Efficient Localization-Free Routing Protocol
  for Underwater Wireless Sensor Networks*, 2012](https://doi.org/10.1155/2012/307246),
  section 3: periodic depth and residual-energy knowledge, a list of shallower
  candidates ordered by energy, immediate forwarding by the first candidate,
  longer energy-dependent holding for others, and suppression on overhearing.
  A sink computes per-source received/generated ratio and floods feedback when
  it falls below the threshold; subsequent samples carry the ratio, and a
  waiting node suppresses with that probability. Feedback broadcasts use
  deterministic per-node delays. In `FeedbackLoss` the sink deliberately
  discards sequence 1, so sequence 2 produces feedback of 0.5. The seed-0
  third sample retains a second forward; the no-feedback control suppresses
  it. The ratio denominator is the largest received source sequence, which
  assumes a single uninterrupted, in-order source stream. For a candidate
  after the first, the holding time is `(1 - residual/initial) * holdSlot +
  priority`, where the priority for the second candidate is `2 * holdSlot` and doubles
  for each later list position; the first sends immediately. `holdSlot`
  supplies both the maximum energy term and initial priority value. Sink feedback has a bounded hop count and is not
  reliable under collision or loss.
* The `dbr` policy is a depth-ranked comparison using the same candidate-list
  machinery and holding slots, not a full implementation of original DBR.
  Therefore the lifetime case compares these modeled policies only.

Depth is `depthOffset - mobility.z` in metres, so changing mobility updates
both measured depth and pairwise geometry. The node IDs must be unique in
1–255, storage capacity positive, and `wlan0` configured for broadcast.
Neighbors and routes expire independently. Advertisements carry at most 32
neighbor IDs and data carries at most 32 candidate IDs. Pending feedback is
bounded by `maxSeen`, and packet duplicate entries expire or are evicted at
that limit. Thus late duplicates can be delivered again after expiry or
capacity eviction. Frames are ASCII-encoded and must fit the configured
interface MTU including
28 bytes of IPv4/UDP headers; a frame that does not fit raises an error rather
than relying on IP fragmentation. The payload boundary test sets an MTU of
1024 bytes. Packet metadata is not carried through the overlay. Multiple
sources share radio resources, but sink ratio accounting assumes
sequence numbers start at one and do not reset. Restart and multi-sink
feedback behavior have not been qualified.
