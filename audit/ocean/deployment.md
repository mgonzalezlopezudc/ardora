# Thirty days of coastal observations

## Study design

Use the same 30-day observation horizon, physical front times, station positions,
equipment outages and indexed channel draws for every alternative within a seed.
Compare periodic and event-triggered sampling and measure the incremental benefit
of autonomous reassignment and backhaul failover. Report every run at 128, 256
and 512 stations for eight seeds. A trial is one simulated deployment.
Do not treat packets from the same run as independent trials.

The principal outcome is the fraction of environmental episodes that produce
a fresh warning at shore. Count every scheduled event, including those with no
surviving instruments. Also measure delivery, time to warning when detected,
temperature reconstruction error, age, energy, first depletion, coverage and
completed versus missed mission tasks. Account for all generated records,
including those still aboard at the horizon. Keep any smaller packet-level
validation distinct from fleet-scale service estimates.

## Results

**Choose Resilient for warning coverage in this scenario. Budget for earlier
battery replacement.** At 512 instruments the combination detected 230 of
240 simulated events. Adaptive alone detected 222 and Periodic detected 95.
Adaptive had the lowest mean map error. A policy decision depends on whether
the service needs to detect past events or estimate current conditions.

| Mean across eight 512-instrument deployments | Periodic | Adaptive | Resilient |
|---|---:|---:|---:|
| Events detected | 39.58% | 92.50% | 95.83% |
| Warning latency among detections, h | 1.53 | 1.87 | 1.83 |
| Reports delivered / generated | 91.52% | 91.31% | 99.95% |
| Mean age at delivery, h | 1.30 | 1.46 | 1.41 |
| Fresh map coverage | 55.68% | 55.75% | 60.98% |
| Map root mean square error, °C | 1.111 | 1.083 | 1.116 |
| Tasks completed | 97.5% | 97.5% | 100% |
| First sensor depletion, days | 29.78 | 26.96 | 26.95 |
| Depleted instruments | 7.88 | 132.50 | 134.38 |
| Vehicle and instrument load, MJ | 48.97 | 48.97 | 49.96 |
| Transfer losses at berth, MJ | 7.63 | 7.63 | 7.79 |
| Load per delivered report, J | 435.42 | 361.52 | 337.09 |

Adaptive raised detection by 52.92 percentage points on average. Its paired
gain ranged from 40 to 63.33 points with a sample standard deviation of
7.65 points. Recovery added one event per deployment. At 128 and 256 sites,
Adaptive and Resilient detected 96.67% and 100% respectively. The same
front schedule and synchronized sampling explain why adding more sites
does little for Periodic. Larger batches take longer to reach shore.

Resilient raised map error over Adaptive in all eight 512-instrument pairs
by 0.011 to 0.064 °C. Shore can learn of a past event after it has already
ended. A delayed warm observation may then displace a cooler map value.
These measurements do not separate the effects of report age, outages
and depletion. The detection-conditioned latency also compares different
subsets of events. A shorter mean among detections can coexist with more
missed fronts.

## Model and boundaries

The [simulation](../../src/ardora/applications/observatoryfleet/Fleet.cc)
uses explicit events for tasks, ranging, collection, charge transitions,
handover and delivery. Each of four arrays holds one state per instrument.
Control and payload transfers use modeled service times. The packet trials
in [phases 7 and 8](qualification-6-10.md) run separately. No packet-level
throughput, interference or field-performance inference follows from this
month-long experiment.

* **Acquisition.** One daily front begins between 02:00 and 20:00. It raises
  temperature from 12 to 16 °C for one hour per sector, arriving 300 s
  later in each successive sector. Uniform measurement error is bounded by
  ±0.05 °C. Every instrument reports at 3 h intervals starting at time zero.
  Adaptive and Resilient also check every 20 minutes and queue threshold
  transitions. The eight-place queue drops its oldest entry when full.
  Every acquisition costs 0.00480816 J. Standby draws 36 µW. Initial energy
  is uniform from 99 to 141 J. These are scenario inputs.
* **Collection.** On each poll one slot of 2 s is reserved per site, enough
  for eight 41-byte attempts at 8 kbit/s. A transmit attempt draws 0.5 W
  during serialization. Poll-time outcomes use failure probability
  `0.08 + 0.06 sin(2πt / 44700)` with time in seconds. Failures remain
  queued. The batch arrives after all slots plus 0.1 s. The indexed draws
  use trial, sector or site, cycle and acquisition time as appropriate,
  so one policy's extra traffic cannot shift the next policy's random stream.
* **Navigation.** The four collection positions are 600, 750, 900 and
  1,050 m along a line. The vehicle commands 1.5 m/s and initially achieves
  93–98% of planned displacement. A transponder echo resolves the remaining
  travel under ideal sound speed and known approach direction. A corrected
  peer holding station can supply a reference if the transponder is absent.
  Collection requires position error at most 40 m. Correction and homing
  assume reliable propulsion and a known return path. These dynamics cannot
  establish three-dimensional localization accuracy.
* **Dispatch.** At 30 minutes and every three hours thereafter the dock
  issues four tasks. Vehicle index 1 is unavailable on the half-open interval
  from day 5 to day 8 (elapsed days). Resilient rotates its 24 tasks among
  the remaining three vehicles. A task requires sufficient stored energy,
  a 12 kJ reserve and at least 1,800 s before the end of its cycle. The
  vehicle hands over reports on return and queues for the single berth.
* **Power.** The 240 kJ vehicle store starts at 95%. Baseline draw is
  0.6 W, propulsion adds 40 W and ranging or collection adds 2 W.
  The dock uses 195.8 W at 86.5% DC efficiency, or 29.5 W at 81.8% in
  LowPower. These approximate [digitized operating points](../../showcases/autonomousobservatory/README.md#charging-and-endurance)
  come from Casaucao and Triviño, Figure 10. Above 80% charge the model
  halves power at fixed efficiency and releases the berth at 95%. The
  taper and loads are sensitivity choices. Chemical aging, charger
  alignment, gateways and shore power are outside the energy budget.
* **Recovery.** Buoy 0 loses radio service on elapsed days [11,13) and
  buoy 1 on [12,14). Without recovery, the receiving buoy discards a batch
  during its outage. With recovery it tries its peer after 1 s. The other
  buoy uses satellite if its own radio is unavailable. Each buoy has a
  separate serialized queue per service. VHF takes 1.5 s per record plus
  0.1 s per batch and satellite takes 3 s per record plus 30 s per batch.
  Availability is evaluated on admission.
* **Scoring.** A completed task means a return with a manifest, even an
  empty one. Detection is the first shore arrival per acquisition day at
  or above 15 °C and younger than 3 h. Latency starts at the first sector's
  onset. A 20-minute grid starting at 600 s scores every site against the
  actual field 2,160 times. The map retains the latest acquisition, using
  12 °C before first delivery. Coverage requires an observation younger
  than 3 h. Age averages all delivered records. First depletion measures
  time to the first failed instrument. Blank values indicate no depletion
  by day 30 or an undefined conditional mean, depending on the column.

## Controls and reproduction

With seed zero and 512 sites, disabling one vehicle's beacon and denying
peer ranging yielded 796 successful collections. Enabling peer assistance
gave 232 peer fixes and 950 collections. A peer can respond only while it
holds a corrected position. Under LowPower, 681 tasks completed, 278 were
refused and one remained pending. Blackout still completed visits but
delivered zero readings. The checker reconciles records in queues, overflow,
gateway loss and delivery. No run has a partially delivered batch at cutoff.

Use the [reproduction commands](../../showcases/observatoryfleet/README.md).
The [trials](deployment/trials.csv) include three policies at three sizes
for seeds 0–7. The [paired differences](deployment/differences.csv) subtract
the baseline from the alternative within each seed. The [controls](deployment/controls.csv)
repeat three seed-zero rows and include six failure and recovery controls,
for 78 unique runs. The front hash covers the ordered daily start times.
The [interactive comparison](../../showcases/observatoryfleet/doc/results.html)
works offline. Use the complete rows for reanalysis.

The first review found a sample generated at exactly 2,592,000 s before
the simulation stop event. It had no opportunity for collection. The final
runs use the half-open acquisition interval [0, 2592000) and include
standby to the endpoint. Periodic at 128 sites and seed zero now generates
30,720 reports. All tables here use the corrected runs.
