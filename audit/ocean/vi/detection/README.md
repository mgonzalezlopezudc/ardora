# Does a local temperature baseline improve event detection?

**Use the local moving average as the next experimental baseline.**
It detected 1,155 additional events across the same 2,920 moving
patches. The sector correction changed no flags in any deployment.
Its additional complexity brought no measured benefit here.

| Shore rule | Events detected | Recall | Warnings | Unmatched |
| --- | ---: | ---: | ---: | ---: |
| Fixed at 17 °C | 970 | 33.22% | 35,135 | 34,165 |
| Seasonal | 2,125 | 72.77% | 2,126 | 1 |
| Seasonal with spatial correction | 2,125 | 72.77% | 2,126 | 1 |

Across [eight paired years](scores.csv), the mean recall gain was
39.55 percentage points. Individual year gains ranged from 37.53 to
43.29 points. These are observed extremes across seeds. All detectors
shared the same 67,049,368 shore receipts. The two adaptive rules
produced byte-identical flag logs within each year. The shared-shift
[control](../../../../showcases/observatoryvi/detection/test.cc) shows
a case where the sector correction does change a decision.

The one unmatched adaptive warning illustrates a limit of requiring
two witnesses. In seed 900, site 23 spiked from 16.21 to 21.21 °C at
tick 1777. Its neighbor 22 spiked to 21.23 °C one slot later. The pair
triggered a warning in sector 0. That day's patch was in sector 16.
The adaptive rules still missed 795 events. The [original study](../README.md)
and this replay share the same sampling and network constraints.

## What the detectors know

Each detector sees the same sequence of delivered observations for the
managed multimodal policy (P2). A detector can use acquisition time,
arrival time, site and temperature. Only the scorer reads the event list.
All three use the [same warning rule](../../../../showcases/observatoryvi/rescore.py).
Two adjacent sites in the same sector must flag readings at most two
slots old at the end of the arrival slot. A warning starts a six-slot
cooldown in that sector. A warning earns credit once per event if a
witness sampled inside the moving patch and the warning met the deadline.
An unmatched warning can include a repeat.

* **Fixed** flags a reading at or above 17 °C.
* **Seasonal** tracks slow changes with a separate moving average at
  each site. A reading at least 1 °C above the previous level is high.
  The first reading initializes the level without raising a flag.
  After classification, the level moves by the deviation clipped to
  ±0.5 °C times `1 − exp(−gap in slots / 72)`, where elapsed
  time is the gap between acquisitions. This gives a one-day time
  constant. A gap over three days resets the level. Older or repeated
  acquisitions do not update it.
* **Spatial** subtracts a shared shift from that same deviation before
  applying the 1 °C threshold. At the start of each arrival slot, it
  takes the median of the most recent deviations from distinct sites
  in the same 64-site sector, including the site's own prior deviation
  if available. Samples older than 12 slots drop out. Fewer than 16
  sites gives a zero correction. The level update stays unchanged.

For example, a 1.2 °C increase clears the local threshold. If recent
readings in the sector are already 0.6 °C above their own baselines,
the corrected increase is only 0.6 °C. Both rules can still flag the
first slot of a sudden sector-wide shift.

## Reproduce

From the repository root with Python 3.14 and a C++17 compiler, allow
about 1.2 GB for the receipt logs. Use a fresh output directory.

```bash
work=$(mktemp -d)
python3 showcases/observatoryvi/detection/compare.py "$work/run" --jobs 4
cmp "$work/run/scores.csv" audit/ocean/vi/detection/scores.csv
```

The runner compiles the original study, [replay](../../../../showcases/observatoryvi/detection/replay.cc)
and detector controls. It regenerates P2 with 24 acoustic admissions
per window and checks every numeric summary field plus the archived
event, daily and fixed-threshold file digests. Only seed 900 had a full
receipt digest in the original archive. The [manifest](manifest.json)
records all eight regenerated receipt digests and source identities.

The original bundle carries a threshold bit. Replay reconstructs the
temperature at the acquisition tick from the deterministic environment
for delivered samples only. It assumes shore can obtain the numerical
reading at unchanged network cost. The fixed high-reading log must
match the archive byte for byte before scoring. The detector parameters
are engineering choices for this synthetic field, which generates 2 °C
patches and occasional 5 °C spikes. The moving average tracks seasonal
change without fitting an annual cycle. These reused seeds provide an
exploratory comparison and cannot establish performance in field data.
