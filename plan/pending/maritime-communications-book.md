# Maritime and Underwater Communications

*Principles, protocols and simulation with ARDORA*

**Expanded book · Nine parts, 70 chapters and ten appendices**

The original seven parts below form the foundation. The
[course map](../../doc/src/course.rst) adds two paths through the remaining
material. Part VIII follows a [connected harbour](../../doc/src/systems/50.rst)
through monitoring, collection, cooperative missions, intermittent contacts,
charging and fleet scale to a [design review](../../doc/src/systems/59.rst).
Part IX starts with [module ownership](../../doc/src/development/60.rst)
and ends by [testing an access policy with two senders](../../doc/src/development/70.rst).

Use the [experiment finder](../../doc/src/experiments.rst) to locate a
study by question and the [inventory](../../doc/src/book-materials.csv)
to locate a source by chapter. Appendices A–J follow the numbered course
in the [manual contents](../../doc/index.rst). The original edition review
below records the decisions for Chapters 1–49.

A ferry turns while its old course remains on a chart. An underwater vehicle
declares arrival while still outside the sampling area. A buoy receives every
temperature reading while the laboratory misses one. In each case, the reader
must reconstruct what a particular node could have known at a particular time.
By the final project the reader should be able to design a network, predict
where it will fail and defend a design decision with measurements.

## Audience and scope

Assume familiarity with digital communications, networking, OMNeT++ and INET.
Assume no knowledge of ships, navigation, oceanography, marine radio or
underwater communication. Introduce each maritime term at the point of use.
A reader should be able to follow the argument with pencil and paper before
opening a configuration.

The first edition reorganizes the [user guide](../../doc/src/users-guide/ch-maritime.rst)
and [maritime tutorials](../../tutorials/maritime/doc/index.rst). Keep the
[showcases](../../showcases/maritime/index.rst) as a laboratory collection.
Draw on selected experiments and the [research guide](../../doc/src/researchers-guide/index.rst)
where the book needs evidence. Keep installation, compatibility, the glossary,
standards references, development, migration and the API accessible alongside
the book. The [earlier documentation roadmap](maritime-documentation.md)
records prior experiments and checks. Its results provide leads for reproduction.

## Reading order

Read Parts I–VII in order for the full course. The arrows below show the
knowledge needed to enter each part. A reader interested in underwater
networking can go directly from I to III. Part VI brings both media together.

```mermaid
flowchart TD
    A["I · The maritime environment"] --> B["II · Maritime radio"]
    A --> C["III · Underwater channels"]
    C --> D["IV · Underwater networking"]
    D --> E["V · Localization and autonomy"]
    B --> F["VI · Integrated maritime networks"]
    D --> F
    E --> F
    F --> G["VII · Evaluation and design"]
```

Part I gives both paths the geometry, timing and link-budget conventions
they need. Part IV uses known node positions or supplied depth estimates.
Part V asks how a vehicle obtains those estimates and what happens when
they are wrong. Introduce controlled comparisons in the first experiment.
Part VII develops the methods needed to defend a conclusion across runs.

## Syllabus

Each chapter has a question the reader should be able to answer. Each part
ends with practical work that draws on the preceding chapters. Links identify
candidate material to adapt. They do not certify coverage or reproduce results.

### Part I — The maritime environment

*What makes communication at sea different?*

| Chapter | Reader's task |
|---|---|
| 1. A network at sea | Sketch the ferry, survey and observatory scenarios. Locate ships, stations, satellites, buoys and submerged instruments. |
| 2. Understanding motion and geography | Plot heading, course and drift on a nautical chart. Convert depth and seabed elevation to clearance using one reference level. |
| 3. Choosing a communication medium | Compare radio, sound, light and physical collection by range, rate, delay and energy. Separate spreading, absorption and receiver thresholds. |
| 4. Our first maritime network | Map the sketch to ARDORA nodes and interfaces. Predict the first and last bit arrivals and follow one sample to shore. |

**Practical work.** Draw the 25 m path in [At sea](../../doc/src/users-guide/at-sea.rst)
and time [tutorial Step 1](../../tutorials/maritime/doc/index.rst). Change distance
and rate separately. Then account for the two address-resolution frames in
the [150 m gateway example](../../doc/src/users-guide/ch-maritime.rst).
Several inputs differ between the examples. Use the paired gateway runs to
isolate the surface link. Record sampling and arrival times now and save
the formal treatment of freshness for Chapter 43.

### Part II — Radio communications at sea

*How do vessels communicate with one another and with the coast?*

| Chapter | Reader's task |
|---|---|
| 5. Radio propagation over the sea | Combine direct and reflected fields and estimate the receiver margin. |
| 6. Antenna height, diffraction and the radio horizon | Calculate geometric visibility and explain why a grazing path can still incur substantial loss. |
| 7. Maritime radio services and spectrum organization | Match a communication need to a service, channel and station role. Distinguish regional assignments from example settings. |
| 8. The Automatic Identification System (AIS) | Decode identity, position and motion. Predict where the vessel could be when the report arrives. |
| 9. Sharing the AIS channel | Reconstruct the slot maps of two ships that hear different neighbours. |
| 10. The VHF Data Exchange System (VDES) | Resolve competing requests for one transmitter and distinguish a grant from a completed transfer. |
| 11. Maritime satellite communications | Estimate a usable pass from elevation and timing. Separate geometric visibility from access and onward delivery. |
| 12. Maritime information services and navigational warnings | Reconstruct the notices on a ship's bridge after a missed cancellation. |

**Practical work.** Follow the [ferry track](../../showcases/ais/vesseltracking/doc/index.rst)
through a reporting gap. Then use the separate [A Coruña port exercise](../../showcases/vdes/coruna/doc/index.rst)
to compare the authority's record with the ship's display. Ask which new
message would resolve each disagreement. A position update and a cancellation
have different meanings.

### Part III — The underwater communication channel

*What happens to a signal travelling through water?*

| Chapter | Reader's task |
|---|---|
| 13. The physical properties of seawater | Read a vertical profile and relate temperature, salinity and pressure to sound speed. Distinguish a current from a sound-speed gradient. |
| 14. Underwater acoustic propagation | Predict travel time and transmission loss. Keep acoustic reference quantities and power ratios explicit. |
| 15. Refraction, reflection and multipath | Draw direct, reflected and bent paths. Calculate excess delay and predict frequency-selective fading. |
| 16. Ambient noise and interference | Integrate a noise spectrum over the receiver band and add competing signals in linear units. |
| 17. Acoustic modems and packet reception | Account for preamble, framing and rate. Explain when an arriving signal produces a decoded packet. |
| 18. Underwater optical communications | Calculate beam footprint and attenuation. Check pointing and receiver field of view. |
| 19. Choosing between acoustic and optical links | Compare energy per delivered reading over a common observation interval. |
| 20. Measured channels and propagation models | Identify which inputs came from measurements, which came from a propagation solver and which were assumed. |

**Practical work.** Use the [physics explorer](../../tutorials/maritime/doc/explorer.rst)
to predict loss, then work through [Lab 1](../../tutorials/maritime/doc/labs.rst).
Use Step 3's fixed geometry to compare interface policies. Supply a short
introduction to the buoy's forwarding role and how to count unique readings
so readers can run this comparison before studying gateways in Part VI.
The explorer uses 12 kHz in Lab 1 while Step 1 defaults to 11.52 kHz.
Compare travel times directly and match the noise and signal settings
before comparing received powers. Check the
[water-column calculation](../../doc/src/users-guide/water-column.rst)
against a [ray-tracing replay](../../showcases/underwater/bellhop/doc/index.rst)
where the assumptions agree. A solver output is a prediction.

### Part IV — Underwater networking

*How can several devices share a channel with long propagation delays?*

| Chapter | Reader's task |
|---|---|
| 21. The consequences of long propagation delays | Convert departure intervals into arrival intervals at each listener. |
| 22. Random access and carrier sensing | Explain how a correct idle observation can precede a collision. |
| 23. Reservation protocols and scheduled access | Size a guard interval and compare the wait for a slot with the cost of a handshake. |
| 24. JANUS and underwater interoperability | Interpret a short acoustic announcement and identify what compatible receivers can infer. |
| 25. Underwater network architectures | Choose between a direct link, a relay chain and a mobile collector for a given deployment. |
| 26. Flooding and depth-based routing | Calculate relay deadlines and determine whether an overheard copy can suppress a duplicate. |
| 27. Geographic and link-aware routing | Compare progress toward a destination with evidence of a usable next hop. List the information each relay needs. |
| 28. Reliability, retransmissions and energy consumption | Account for retries, listening and duplicate forwarding per unique delivery. |

**Practical work.** Compare [four access schedules](../../showcases/underwater/scheduling/doc/index.rst)
on one topology. Then trace the first forwarded copy and any duplicate in
the [routing experiment](../../showcases/underwaterrouting/doc/index.rst).
Report separately what changed in access and in forwarding. Use the contention comparison in [Lab 2](../../tutorials/maritime/doc/labs.rst)
here. Its current script runs both contention and localization scenarios
together. Provide separate commands and checks before assigning them
independently.

### Part V — Localization, mobility and autonomous vehicles

*How does an underwater vehicle know where it is and where to go?*

| Chapter | Reader's task |
|---|---|
| 29. Underwater positioning and navigation | Identify which position references remain available after a dive. |
| 30. Acoustic ranging | Convert a round-trip time into range after accounting for the responder's wait and motion. |
| 31. Localization from multiple measurements | Intersect range constraints and identify ambiguity or poor beacon geometry. |
| 32. Dead reckoning and sensor fusion | Propagate a position estimate between fixes and quantify the effect of a missing update. |
| 33. Vehicle motion and environmental disturbances | Predict how a current shifts the realized track relative to the planned route. |
| 34. Autonomous survey missions | Compare the controller's arrival declaration with the vehicle's true distance from a sampling site. |
| 35. Cooperation between underwater vehicles | Reconstruct which bids each participant received before assigning work. |
| 36. Energy management, rendezvous and docking | Budget a return trip and distinguish berth reservation from energy actually transferred. |

**Practical work.** After Chapter 33, complete the moving-relay portion
of Lab 2. Compare `MobileLocalizedVbf` and `MobileUncompensatedVbf` using
the relay's unavailable estimates and the buoy's unique deliveries.
Separate the optional `MobileLocalized3d` comparison from the core exercise.
The combined lab currently requires INET's `VisualizationOsg` even in
command-line mode. Check plot generation separately if the run set changes.

Follow the [autonomous survey](../../tutorials/maritime/doc/autonomous-survey.rst).
Overlay estimated and true positions at every declared arrival. Report
sites reached within tolerance, energy remaining and any missed return.
Keep simulator truth available to the evaluator and record explicitly
which controllers have access to it.

### Part VI — Connecting the underwater and surface networks

*How does information reach its final destination?*

| Chapter | Reader's task |
|---|---|
| 37. Surface gateways and protocol interworking | Trace a reading across a change of network and identify the queue where it can wait. |
| 38. Marine observations and their representation | Preserve source, sequence, units and sampling time across retransmissions and format changes. |
| 39. Intermittent connectivity and store-carry-forward communication | Draw a time-ordered route through two encounters and reverse them to test feasibility. |
| 40. Delay-tolerant networking and the Bundle Protocol | Follow one stored bundle through admission, forwarding and expiry. Distinguish its lifetime from sample age. |
| 41. Scheduling contacts and selecting routes | Check contact order, available bytes, pacing and deadlines before accepting a route. |
| 42. Selecting among multiple communication technologies | Rank feasible links for delay or energy under a stated delivery objective. |
| 43. Information freshness and observation quality | Calculate age on the display, time within an age limit and gaps in coverage. |
| 44. End-to-end reliability and delivery confirmation | Decide which acknowledgements establish link success, storage or application delivery. |

**Practical work.** Return to the observatory. Diagnose the missing reading
in Step 2, then use Step 4 to test expiry at the destination. Use Step 5
to check the effect of visualization when 3D support is available. Compare
[cable and coastal radio](../../showcases/maritimegateway/freshness/doc/index.rst)
and examine [satellite contacts](../../showcases/vdes/constellation/doc/index.rst)
in Lab 3. Produce a per-source timeline for each scenario. Keep separate
runs distinct when proposing a combined observatory design.

### Part VII — Designing and evaluating maritime networks

*How do we know whether our conclusions are trustworthy?*

| Chapter | Reader's task |
|---|---|
| 45. Choosing the appropriate level of model fidelity | Identify the simplest model that can exhibit the failure under study and one effect it omits. |
| 46. Designing controlled simulation experiments | Fix the workload, choose controls and specify the observation point and comparison before running. |
| 47. Comparing simulation results with field measurements | Match units, locations, times and measured quantities before calculating residuals. |
| 48. Understanding uncertainty and model limitations | Separate run-to-run variation, uncertain inputs and missing mechanisms. Identify a conclusion each could reverse. |
| 49. A complete maritime monitoring mission | Recommend a design against explicit coverage, freshness and energy objectives and defend its limits. |

**Final project.** Start with the [two-source monitoring mission](../../showcases/maritimecapstone/doc/index.rst).
Compare `AcousticOnlyDtnPass` and `HybridDtnPass`. In the latter the fixed
sensor sends its first three readings by light and the fourth by sound.
The vehicle sends all four by sound in both runs. Hold the workload and
contact schedule fixed. Multiply each node's mean power by the 34 s run
duration. This accounts for underwater radios, including idle listening.
It excludes propulsion and the shore link.

The [analysis script](../../showcases/maritimecapstone/analyze_capstone.py)
reports an aggregate shore count. For each point in the shore application's
`shore.app[1]` vector `observationDelay:vector`, subtract the delay from
the receipt time. Match the recovered sampling time to the fixed sensor
(1, 5, 9, 13 s) or the vehicle (2.5, 7, 11.5, 16 s), allowing for rounding.
This works because the schedules are disjoint. With coincident samples,
record source and sequence explicitly.

In release run 0 each configuration delivered four readings per source
at the same receipt times. The fixed sensor's radio energy fell from
12.31 to 7.01 J. Ask why the earlier underwater arrivals saved energy
without making the display fresher. Mark the 18 s contact opening on the
timeline before recommending a different modem.

Submit a network diagram, predicted bottleneck, reproducible configurations,
per-source results and one counterexample to the recommendation. Use
[field comparisons](../../doc/src/users-guide/measured-links.rst) to explain
what evidence would justify extending the result to a real site.

## How a chapter teaches

1. Open with a decision and ask for a prediction.
2. Build physical intuition with an annotated chart, cross-section or timeline.
3. Derive the relationship that controls the decision. State units and assumptions.
4. Work a numerical example, then change one input to expose the limit of the explanation.
5. Explain the engineering consequence and why a protocol makes a particular choice.
6. Connect the mechanism to ARDORA modules, parameters and observable events.
7. Run a baseline and a comparison. Give an expected observation and a diagnostic for disagreement.
8. Interpret the result, including alternative explanations and limits.
9. Summarize what the reader can now decide and connect it to the next chapter.
10. Set exercises in calculation, reasoning and simulation. Give a worked answer or checkable outcome.
11. Point to primary references, applicable editions and model coverage.

Use this sequence flexibly. A chapter about warning cancellation needs a
message history more than an equation. A chapter about propagation needs a
scaled diagram or an explicit indication of exaggerated dimensions.

### Worked outline for Chapter 22

Two sensors are 300 m apart. A begins transmitting at 0 ms. B listens at
150 ms. Should B transmit? Assume an unobstructed path, adequate received
power, negligible detection time and a 400 ms burst.

| Quantity | Radio in air | Sound in water |
|---|---:|---:|
| Assumed speed | 300,000,000 m/s | 1,500 m/s |
| Travel time from A to B | 1 µs | 200 ms |
| Has A's leading edge reached B at 150 ms? | Yes | No |

Place a buoy midway between them. Each acoustic signal takes 100 ms to
reach it. If B sends for 400 ms beginning at 150 ms, mark A's arrival
from 100 to 500 ms and B's from 250 to 650 ms. The overlap lasts 250 ms.
B heard silence correctly. Whether either packet survives depends on the
receiver. Ask readers to move the buoy and recalculate before consulting
the [arrival diagrams](../../doc/src/users-guide/sharing.rst).

### Test the prediction in ARDORA

Use [schedule.ini](../../showcases/acousticnetwork/schedule.ini) to test
the timing argument. The geometry is the same. The simulated carrier-sense
frames last 980 ms. Mark **report ready**, **transmission starts** and
**signal reaches the peer** separately.

From an activated release build at the repository root, run the following
pair. Use separate output directories because the configuration name and
run number stay the same.

```bash
cd showcases/acousticnetwork
results=$(mktemp -d)
ardora --release -u Cmdenv -f schedule.ini -c Sense -r 0 \
  --cmdenv-express-mode=false --result-dir="$results/base" >"$results/base.log" 2>&1
ardora --release -u Cmdenv -f schedule.ini -c Sense -r 0 \
  '--*.sensorB.app[0].startTime=1.4s' \
  --cmdenv-express-mode=false --result-dir="$results/early" >"$results/early.log" 2>&1
grep -B1 'Transmission started:' "$results"/*.log
grep -F 'sink.app[0] packetReceived:count ' "$results"/*/*.sca
```

In both runs A starts at 1.300 s. Its leading edge reaches B at 1.500 s.
Predict the outcome before reading these observations from the release runs.

| B's first report ready | First transmission by B | Reports delivered at the buoy |
|---|---|---|
| 1.600 s | 2.480 s, after hearing A | 4 of 4 |
| 1.400 s | 1.400 s, before hearing A | 2 of 4 |

In the early run the first two arrivals overlap for 880 ms. The second
pair survives. Check B's second transmission at 7.680 s before assuming
that periodic reports always produce periodic collisions. The example
establishes a timing mechanism for this configuration. Two runs cannot
estimate the probability of loss for a fleet.

In Chapter 23 extend the comparison to [all four schedules](../../showcases/underwater/scheduling/doc/index.rst).
Use Immediate and Sense as baselines for Slots and Assigned. Recalculate
airtime for each interface. Sense also changes framing overhead, so comparing
it with Immediate cannot isolate the cost of listening.

## Editorial sequence and acceptance

1. **Map the source material.** The book editor assigns every existing guide
   and tutorial section, diagram, video, interactive calculation and named
   anchor a destination. Record whether to reuse, split, revise or write
   anew. Preserve deep links or provide a tested route to replacement content.
2. **Pilot the teaching pattern.** Draft Chapters 1–4 and the Chapter 21–23
   sequence. The subject reviewer checks definitions, assumptions, diagrams
   and numerical examples. Ask a reader familiar with INET to predict a result
   without looking up an unexplained maritime term.
3. **Develop both paths.** Write II and III from the common foundation.
   Continue through IV and V, then integrate VI and VII. Keep the five-step
   tutorial runnable in its original order, with links back to each lesson.
   When visiting a step early, supply its own prerequisites and baseline.
4. **Verify the lessons.** The experiment reviewer checks commands in a
   fresh shell, configuration names, units, controls, outputs and boundary
   cases. Label synthetic examples, measurements and model defaults.
   Check standard-specific claims against the cited edition and implemented
   subset. Record missing evidence explicitly.
5. **Verify the book.** Build with `make check-manual` and `make preview-manual`.
   Inspect the rendered reading order, local links, figures, interactive
   controls and optional-feature instructions. Run the tutorial checks and
   each changed exercise. Verify that readers can complete both paths
   without relying on skipped chapters.


## Edition review

All seven parts are available from the [book contents](../../doc/index.rst).
The [learning map](../../tutorials/maritime/doc/learning-map.rst) also
provides shorter routes. Each of the 49 chapter titles matches the syllabus.
The five tutorial pages retain the original experiments. Lab 2 now separates
the access and navigation comparisons from the optional 3D replay.

The manual check and preview builds passed. The review followed the chapter
sequence in both directions, checked the original section destinations and
media, and exercised the arrival diagram and physics explorer at desktop and
phone widths. The command-line labs, tutorial checks and selected release
experiments reproduced the classroom examples. These checks cover the
supplied scenarios. They do not establish performance at sea.

Three findings affect the interpretation of the results.

- The access comparison changes MAC overhead as well as listening behavior.
  Chapter 46 identifies both changes. Chapter 48 distinguishes the five
  initial seed pairs from the fifteen additional pairs.
- The missed ground contact leaves one reading waiting after shore receives
  the first. Chapter 41 distinguishes expiry of the relay's local copy from
  failure to deliver.
- Both monitoring runs give the same shore receipt times despite a reduction
  in sensor radio energy. Chapter 49 separates the sink's 30 s limit from
  the exercise's 10 s display target.

The review did not include a classroom trial, fresh field measurements,
regeneration of external acoustic solver data or a live Qtenv walkthrough.
A useful first reader test is to ask for a prediction before revealing the
outcome of the carrier-sense and monitoring experiments.

## Original design review

**Recommendation.** Keep the seven parts and use the proposed chapters as
teaching units. Decide where to combine short units after piloting them.
The most consequential change is to separate the knowledge of a simulated
node from the true state available to the experimenter.

| Issue found in review | Resolution in the plan |
|---|---|
| The paper collision and the existing carrier-sense baseline have different outcomes. | Chapter 22 changes one start time to expose the difference. Chapter 23 introduces the scheduled alternatives. |
| The moving relay needs localization before the original combined lab teaches it. | Split the learning tasks between Parts IV and V. Retain the combined lab as a regression check and document its 3D dependency. |
| Aggregate delivery and mean power cannot establish freshness or whole-vehicle endurance. | Chapter 49 reconstructs sampling times, checks both sources and bounds the energy claim to the measured radios. |

The pilot identified three priorities for the full manuscript.

- **Source coverage.** Develop Chapter 7 from service and spectrum references
  applicable to a stated region. Expand Chapters 13–16 with the physical
  assumptions and reference levels behind the channel models. Verify
  these topics against primary sources before drafting numerical rules.
- **Chapter boundaries.** Split [vehicle motion, access and routing](../../doc/src/users-guide/ch-underwater.rst)
  across IV and V. Separate [contact planning](../../doc/src/users-guide/ch-bundles.rst)
  from transport details. Keep detailed parameter lists and wire formats
  available for reference without requiring them on a first reading.
- **Independent study.** Use the [learning map](../../tutorials/maritime/doc/learning-map.rst)
  to test both routes. Ask a reader to explain why a sensor that heard silence can
  interfere with another sender and why a faster link can leave the age
  of the displayed sample unchanged. A successful build alone cannot
  establish that the sequence teaches those distinctions.
