# Why did the VI adaptive detector miss events?

The archived seasonal detector missed **795 of 2,920** event patches across eight simulated years. Replaying all verified receipt and flag logs reproduces **2,125 hits and 2,126 warnings**. The first observed obstacles in the shore warning pipeline were:

| First observed obstacle | Misses | Share of misses |
| --- | ---: | ---: |
| No patch observation delivered to shore | 1 | 0.13% |
| Patch flags arrived, but none was both within the event deadline and at most two slots old | 598 | 75.22% |
| A timely patch flag existed, but it never formed an eligible adjacent pair | 196 | 24.65% |

A slot is 20 minutes. These are mutually exclusive diagnostic categories, applied in the order shown. “Timely” also excludes the final slot because the original scorer does not emit a warning there. They describe the recorded outcome; they do not prove which single physical change would recover an event. In particular, a received patch flag may be old because the acquisition, underwater collection and backhaul together took time.

The [event table](events.csv) lists every outcome and counts patch receipts, flags, timely flags and matching pair candidates. The [warning trace](warnings.csv) identifies the two sample witnesses and any credited event. Event IDs are `seed:day`, sample IDs are `seed:site:acquisition_tick`, and warning IDs are `seed:sequence`. Matching is performed only after the warning decision. A warning can have no credited event or can credit an event already credited by another warning.

## What happened to patch observations?

The instrumented reruns recorded 21,850 patch samples. Of these, 37 expired in their local queues and 21,813 reached the backhaul and were delivered. None of these tracked bundles expired or was rejected by the backhaul. Among deliveries, 5,040 arrived more than one slot after acquisition and were therefore already too old for the baseline two-slot warning rule at the end of their arrival slot. For the 795 missed events specifically, 4,946 of 5,990 delivered patch observations were already too old. These counts include both flagged and unflagged readings; they are not counts of recovered events.

The trace recorded no acquisition opportunities blocked by sample energy and no pending patch-sample retries blocked by transmit energy or sensor failure. This does not describe energy or failures elsewhere in the network. For the one event with no patch receipt, `907:141`, no patch sample was acquired: four scheduled opportunities were affected by a sensor fault. Removing that fault would make those four *local sampling predicates* pass with the recorded state; the trace does not show whether an actual fault-free rerun would warn.

The [joined lifecycle table](lifecycle-events.csv) contains per-event attempt, energy, delay, expiry and local-condition counts. The [compressed traces and manifest](lifecycle/manifest.json) retain the individual records. All 21,850 tracked samples have one terminal outcome, all event-level delivery counts agree with the archived receipt logs, and every instrumented annual run reproduces VI's numerical summary and event, fixed-flag and daily hashes.

## Isolated warning-rule interventions

These replays use exactly the same observations and seasonal flags. Each changes one warning rule and retains the original event deadline. The detector and network are not rerun.

| Rule | Hits | Warnings | Baseline misses recovered | Baseline hits lost |
| --- | ---: | ---: | ---: | ---: |
| Baseline | 2,125 | 2,126 | 0 | 0 |
| Accept flags up to 12 slots old instead of two | 2,886 | 2,940 | 761 | 0 |
| Require one witness instead of two | 2,301 | 13,137 | 193 | 17 |
| Remove six-slot cooldown | 2,125 | 8,466 | 0 | 0 |

The one-witness rule can lose a baseline hit because an earlier warning starts the sector cooldown. Warning counts include repeats, and these synthetic totals do not establish deployment false-alarm rates. Longer flag age is a promising experiment for this particular field, but also makes the warning rely on older measurements. It is not evidence that backhaul latency alone caused the misses. Per-seed totals are in [counterfactuals.csv](counterfactuals.csv).

The [reproduction guide](../../../../showcases/observatoryvii/attribution/README.md) defines the IDs, trace schema, source validation, and the limits of the single-condition checks. The eight seeds were also used to choose the VI adaptive baseline; results are exploratory and do not estimate field performance or independent generalization.
