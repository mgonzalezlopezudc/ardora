# U113–U116: illustrative coupled operations

The synthetic constrained scenario completes zero of five tasks, versus four in the normal scenario. This deterministic sensitivity study is not a field-performance estimate. The [full traces](results.json), [summary](summary.csv), [docking sweep](docking.json), [source hash](manifest.json), [code and commands](../../../../showcases/observatoryviii/operations/README.md) allow replay.

| Case | Completed / offered | Lost | Distance km | Propulsion J | Charged J | Visits | Satellite messages | Cost |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Normal | 4 / 5 | 0 | 34.3991 | 103197.2354 | 67500 | 2 | 2 | 56 |
| Constrained | 0 / 5 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| Loss only | 4 / 5 | 1 | 36.3991 | 109197.2354 | 67500 | 2 | 2 | 56 |
| Uncertainty only | 2 / 5 | 0 | 21.4164 | 64249.2236 | 0 | 2 | 0 | 50 |
| Environment only | 0 / 5 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Charging only | 4 / 5 | 0 | 34.3991 | 103197.2354 | 7500 | 2 | 2 | 56 |

A lower cost or propulsion total can mean unfinished work. In loss only, vehicle 1 loses task 3 at frame 14, the task is reassigned that frame, and vehicle 2 completes it at frame 21. The paired cases have the same task identities and offer times, but subsequent motion and attempts diverge. There is one deterministic realization per case and no confidence interval.

## Time, navigation and energy

Each frame is 20 minutes, with decisions at its start and movement arrivals at its end. Events record both frame and minutes, and task offer fields are frame indices. The common horizon is 80 frames or 1,600 minutes; at frame 55 unfinished assignments are released and vehicles return. Movement is at most 1 km per frame, and a shorter movement still consumes a frame. Three identical AUVs start at the origin with 56,250 J each. Propulsion is 3 J/m (3,000 J/km), matching the VII reference rate; capacity and charging allocations are proportional synthetic choices, not measurements. There is no hotel, sensing, radio or charging loss. A finite shared pool provides at most 3,750 J per charging frame subject to 56,250 J vehicle capacity. Normal supply is 67,500 J and constrained supply 7,500 J. Each base return is one service visit.

Five tasks occur at fixed frame indices and local-plane kilometre coordinates. The nearest idle vehicle may be assigned if its direct trip, return, and twice its uncertainty radius fit available propulsion energy, and if the acoustic control link is delivered. The radius is a deterministic planning allowance around an exact nominal position, not a sampled error or estimator. Lost vehicles cease moving and retain their energy at loss. Service costs 25 synthetic units per visit and each satellite fallback message costs 3; prices have no currency or real-provider claim. The combined case doubles bottom, SSP and opacity factors, halves alignment, raises the position radius from 0.25 to 2 km, limits charging and loses vehicle 1 at frame 14. Environment groups these four environmental parameters; other controls change one factor.

## Propagation and docking controls

Each acoustic attempt uses a synthetic straight source–receiver path with horizontal range equal to the actual local-plane endpoint separation and endpoint depths 20 and 40 m. Nine equally spaced samples use path depth `20+20u` m and bottom depth `60-15*b*sin(pi*u)` m. The path is blocked when any sampled path depth is at or below the bottom. This discrete clearance test does not guarantee clearance between samples. Sound speed at each sample is `1500+30*s*sin(2*pi*frame/40)-0.08*depth` m/s, varying with depth and with an 800-minute period. Delay is the trapezoidal sum of path-segment travel times using adjacent reciprocal speeds; speed in the trace is path length divided by delay. The synthetic acoustic margin is `15-1.8*range_km-0.04*abs(speed-1500)-2*b*abs(sin(range_km/3))`; delivery requires nonnegative margin and sampled clearance. Propagation delay is recorded but not scheduled into the frame controller. This is not ray tracing or a measured bathymetry or sound-speed profile. In the doubled-bottom environment case the sampled path is obstructed, preventing assignments.

At completed tasks optical and magnetic kilometre-scale proxies remain recorded independently; they do not control assignments. The separate short-range recovery/docking sweep uses distances 0.1, 0.5, 1 and 2 m, turbidity coefficients 0.2 and 1 per metre, and alignment scalars 1 and 0.5. Its optical margin is `2-turbidity*distance_m+2*(alignment-1)` and magnetic margin is `2-3*log10(1+distance_m)+2*(alignment-1)`. These are illustrative dimensionless margins, with no received-power calibration. For example at 1 m and perfect alignment optical margin falls from 1.8 to 1.0 as turbidity increases; reducing alignment to 0.5 lowers magnetic margin by 1. The magnetic proxy is independent of turbidity. The sweep measures modeled margins, not actual docking, reception or recovery success. Satellite delivery and available capacity are assumed.

## Measurement screening and controls

The local corpus was screened through IV's calibration qualification, VII's channel study, and `doc/project/evidence/model` acoustic and optical evidence. IV reports SODAC's missing established bits, paired statistics and independent holdout; even treating its 80 MF cycles as independent gives at most 32 holdout groups and a best simultaneous half-width 0.2735, outside ±0.10. WHOI lacks an eligible-attempt inventory. The optical evidence describes aggregate BER/throughput and publications without matched frame attempts, missed detections and receiver conditions. No qualifying magnetic attempt inventory was identified in the searched local model evidence. These are screens of the available local evidence, not proof that no suitable external acquisition exists. Calibration is **blocked for all three media**; no field outcomes were fitted.

`ingestion.py` applies medium-specific finite and physical context checks and then invokes VII's existing fixed IV 64-bit mean-SNIR gate. The tests feed the same artificial fixture through each context; all three positive screens pass, and missing context, out-of-range alignment and altered outcome hashes are rejected. VII's own synthetic test additionally rejects missing provenance, group leakage and insufficient support. A context declaration is not per-attempt provenance or proof of independent acquisition groups; the IV gate's acoustic profile cannot establish an optical or magnetic model. Qualifying another medium needs a specified compatible receiver statistic and profile, independently established eligible attempts and groups, a frozen split and predictor, authorized and hashed source data, and adequate held-out support under an applicable contract. None of those claims follows from these synthetic checks.

Automated controls check time, bathymetry and SSP sensitivity, optical attenuation and magnetic alignment boundaries, assignment ownership and loss/reassignment, energy, distance, charging pool and tariffs. The tests ran successfully together with VII's ingestion controls. The model omits native packet timing, collisions, actual navigation fixes, empirical propagation, servicing logistics and field prices; these outcomes should guide follow-up experiments rather than deployment decisions.

Only acoustic observations carry sound speed and delay fields. The
optical and magnetic tests evaluate receipt margins without modeling
their propagation times.
