# Observatory VI — can the network recover after a power shortage?

[Observatory V](../../audit/ocean/v/README.md) kept all instruments powered
by construction. Its 99.91% event recall therefore says little about
scarcity. Compare matched annual deployments under a shared low-input
season. Keep native delivery, synthetic campaign performance and field
evidence separate.

## 26. Native access

* **U71.** Use queued 32-byte readings with real OMNeT++/INET packet
  exchanges, multiple sources, delay and loss. Register source identity,
  control traffic, delivery and retry outcomes. Exercise ACK and recovery
  paths in release and debug builds.
* **U72.** Extend the existing binary tone and Slotted FAMA services and
  the OceanAccess distance experiment into a three-way comparison with
  distance-aware handshake and retry. Compare with V on matched offers
  and geometry. Publish the exact protocol subset and observed discrepancy.
  Do not extrapolate a fit to untested loads or call a profile conformant.

## 27. Environmental forcing

* **U73.** Use tracked external BELLHOP arrivals including moving snapshots,
  preserving source, frequency and epoch. Vary bottom depth, sound speed,
  surface conditions and shared noise. Distinguish interpolation or scaling
  from solver results. Test temporal variation and propagation bounds.
* **U74.** Move one hidden patch each day for three 20-minute slots within
  one of 32 sectors. Model aging, drift, biofouling, misleading spikes and
  correlated failures. Derive alarms from received measurements. Use truth
  only for scoring. Check that the threshold can miss and falsely trigger.

## 28. Energy autonomy

* **U75.** Debit sensing, idle loads and failed transmissions. Model storage
  fade, temperature-dependent availability, a discharge curve, conversion
  losses and spill. Retain the battery state across a sustained seasonal
  shortage and eventual restoration. Check energy conservation, cutoff,
  resumption and a no-generation boundary.
* **U76.** Compare fixed sampling and reserve-based duty control. Predict
  service needs from local energy, schedule bounded maintenance and account
  for every replacement input. Require observed depletion and recovery in
  the fixed control. Test service capacity, deferral and energy-neutral
  scheduling under sustainable inputs.

## 29. Heterogeneous communications

* **U77.** Couple 32 mobile vehicles to 2,048 sources. Compare acoustics
  with adaptive optical, near-field magnetic and acoustic service. Enforce
  three-dimensional range, pointing and visibility. Log each bearer,
  fallback cost and delivery. Test deterministic fallback and no viable
  route. Restrict short-range bearers to close inspection passes.
* **U78.** Forward reports through surface gateways with a bounded lifetime,
  custody across contact loss, VDES and satellite service. Account for
  expiration, outstanding reports and duplicates. Independently exercise
  actual BPv7 encoding and decoding on the observation payload. Keep the
  campaign service model distinct from native wire validation.

## 30. Qualification

* **U79.** Independently reconstruct freshness and warning scores from the
  reference receipts. Reject broken inventories and mutated energy,
  delivery and timing evidence. Compare the native and reduced links
  before using any native-derived parameters. Retain the existing
  [field gate](../../showcases/observatoryiv/CALIBRATION.md) unless a new
  qualified dataset supplies attempts and independent holdout groups.
* **U80.** Run 365 days with paired seeds from 900 onward. Test P0 fixed
  acoustic, P1 managed acoustic and P2 managed with automatic bearer
  selection. The management contrast includes maintenance. All policies
  share the same exogenous fields, vehicle tracks and backhaul contacts.
  Report every completed block, reasons for stopping, input digests and
  costs. Publish an offline comparison, Fusion Qtenv snapshots and compact
  release/debug checks. Verify CI after pushing only programme files.

## Predeclared analysis

Use 899 for pilots only. Look at 8, 16 and 32 complete deployment blocks.
The two primary estimates are P1 minus P0 and P2 minus P1 for the fraction
of 365 events detected. Stop at the first look with both paired Student
interval half-widths at most two percentage points or report budget
exhaustion. Divide the 0.05 two-sided error budget across six comparisons
and looks. Treat intervals as approximate under non-normal outcomes and
do not assert precision from zero observed variance. Report freshness,
false warnings, powerless site-slots and bearer use descriptively.

Use slot starts for acquisition and slot ends for warnings. Require two
different neighbouring sites in the same sector with high measurements
no more than 40 minutes old. Suppress further warnings in that sector
for two hours. Match once per day within four hours after onset only
when a supporting reading was inside the moving patch at acquisition.
Count every site at every slot end. A receipt is fresh through age four
hours. Include depleted and unreachable sources. Do not rank policies
across incomparable denominators or omit zero-delivery outcomes.

### Acceptance details

Only the first unique shore receipt counts. Exclude gateway custody,
expired readings and duplicates. Use the newest acquisition even under
reordering. Test the 40-minute and four-hour boundaries, stale and late
arrivals. Rescore warnings for every policy and seed from the complete
high-receipt stream and hidden event log. Independently check the paired
intervals and stopping look. Mutate a non-reference row. Reconstruct
reference freshness from the full receipt log. Supply a selectable
site and vehicle replay in Fusion Qtenv with battery, bearer and receipt
transitions checked against the trace, plus an interactive offline
comparison of the full campaign.

Use newest acquisition for freshness. For corroboration retain the
newest high reading per site until the 40-minute deadline. A subsequent
low reading updates map age without erasing that historical high.
Process simultaneous receipts in backhaul FIFO order.

### Freeze after pilot 899

A five-slot cadence offered about 410 reports per slot to a gateway
with mean service below 383. The pilot lost 522,095 P0 readings to expiry.
Use a six-slot nominal cadence, about 341 offers per slot, in all three
policies. Under scarcity P1 and P2 can extend that period to 9, 18 or
36 slots. The initial 15 J service threshold never fired. For the study
require a negative fortnight projection and at least 4 J headroom, with
one visit per day across the fleet. Days 80–159 receive 7 µW nominal
versus 43 µW elsewhere, scaled by a fixed site multiplier of 0.7–1.3.
Debit all failures. Use the floor of 900 s divided by the native nominal
tone maximum application ACK latency as the acoustic admission quota per
collector, reserving 300 s for transit and offload. This is a conservative
scenario choice, not a measured saturation rate.

At the exclusive horizon score final freshness and suppress a warning
issued exactly at cutoff. Use five moving-solver epochs as an independent
replay check, and seasonal snapshot interpolation for annual links.
Report all bearer attempts including failed short-range probes and the
energy spent on those failures.

## Implementation record

See the [annual study](../../audit/ocean/vi/README.md) and
[reproduction guide](../../showcases/observatoryvi/README.md) for
the observed stopping point, evidence and implementation limits.
