# Replaying VI missed events

This diagnostic uses the eight annual P2 runs and the seasonal shore detector from [VI](../../observatoryvi/detection/compare.py). It identifies the first observed obstacle in the warning pipeline and retains a sparse acquisition-to-shore trace for every sample made inside an event patch. The event geometry selects records for the diagnostic output and is used by the scorer; it does not change sampling, transmission, detector state, or warning decisions.

Each event has ID `seed:day`. A sample and its bundle use `seed:site:acquisition_tick`; each packet attempt appends its transmission tick. Warning IDs are `seed:sequence`. These IDs are local to this synthetic study. A packet attempt is one invocation of the model's `send` function, which can try more than one bearer; it is not a recorded physical packet capture. A bundle here is the study's in-memory `Backhaul::Bundle`, not an implementation of a DTN bundle protocol.

The `decision` rows cover the 16 sites in each of the three moving-patch phases. They record energy before sampling, battery running state, duty period, sensor failure, whether an older sample is queued, spending permissions and remaining acoustic credits. Sample, pending, transmit, local expiry, bundle submission, queue expiry, drop and delivery rows track patch samples through their terminal outcomes. Pending rows record sensor failure and available transmit energy before each retry opportunity, including after the patch has moved on. Transmit rows record total attempt energy, chosen medium and success; their credit count is after the attempt. The model's slot timestamp provides the delay. The trace does not expose every physical bearer attempt, queue position or radio failure mechanism. Non-patch samples are not traced. Event labels do not imply that a sensor knows the truth.

## Reproduction

Use the VI environment and compiler documented in its [detector study](../../../audit/ocean/vi/detection/README.md). VI is a standalone C++ model, not an OMNeT++ launch; no NED run configuration or simulator results are involved. It uses P2, 365 days, 24 acoustic admissions per window and seeds 900–907. The scorer uses the full annual horizon with no warmup. Keep a separate temporary directory for each invocation.

1. Obtain the VI detector replay directories as described in the linked VI guide. Each `SEED` directory must contain `events.csv`, `receipts.csv`, `seasonal/events.csv` and `seasonal/high.csv`. This costs about 1.2 GB for receipts. Already generated matching inputs may be reused.
2. From the repository root, run:

   ```bash
   python3 showcases/observatoryvii/attribution/test.py
   python3 showcases/observatoryvii/attribution/shore.py "$VI_RAW" "$WORK/shore"
   python3 showcases/observatoryvii/attribution/run_lifecycle.py "$WORK/lifecycle" --jobs 2
   python3 showcases/observatoryvii/attribution/join.py "$WORK/lifecycle" "$WORK/shore" "$WORK/events.csv"
   ```

   Set `VI_RAW` to the replay output containing the seed directories and `WORK` to a fresh output root. The lifecycle runner requires its output directory not to exist. It compiles a temporary trace-only copy of VI and deletes the large temporary per-run files after validating and compressing the sparse trace; it does not regenerate receipt logs.

`shore.py` verifies archived hashes for events, full receipts and seasonal flags. It independently repeats the VI warning rule and checks each seed's hit and warning totals against both the archived detector scores and the original scorer. `run_lifecycle.py` checks every numerical aggregate field against VI and the event, fixed-flag and daily hashes for every seed. Its manifest records the compiler and uncompressed trace hashes. `join.py` requires 48 decisions per event, a unique terminal outcome for each sampled patch observation and equality between traced deliveries and the verified receipt log, event by event. These checks show that the instrumentation preserves those archived outputs; they cannot prove every unrecorded internal transition is identical.

## Interpreting the intervention columns

Shore interventions independently change one warning rule while retaining the same delivered observations and previously computed seasonal flags. `age_12` accepts high readings up to 12 slots old instead of two; `one_witness` removes the neighbor requirement; `no_cooldown` removes the six-slot cooldown. Each is a full sequential replay, so an earlier warning can change a later cooldown. The event deadline and truth scoring remain unchanged. `baseline_misses_recovered` and `baseline_hits_lost` therefore both matter. The larger warning counts include repeated event warnings and are not estimates of real-world false-positive rates.

The joined table also counts one-step acquisition opportunities that would pass the current sampling predicate if exactly one named condition were removed, with all other recorded state fixed. For example, `remove_schedule_block` counts unscheduled, powered, healthy, unqueued opportunities at sites with a nonzero duty period. These are local predicate checks, not simulated policy changes or predicted recovered events. Changing a condition can change batteries, queues, future samples, radio traffic and detector baselines. No causal claim about a network intervention follows from these counts.
