# Can the vehicle enter the berth?

The vehicle starts 8 m north-axis distance from its berth and approaches at
0.25 m/s. At 10 s the four anchors fall silent and the Doppler velocity log
(DVL) loses bottom lock. Water tracking underestimates eastward ground speed
by 0.12 m/s. The vehicle can reach the berth physically while its navigation
system still refuses clearance. Restoring the anchors at 24 s gives the first
fresh fix 1.02 s later in this synthetic run.

Run from the ARDORA root with both library pairs built. Each destination
must be new. The checker compiles a standalone C++17 geometry test, starts
13 packet simulations per build and verifies that altering a range or
clearance breaks the checks.

```bash
source ./setenv
python3 showcases/oceannavigation/check.py --mode release --output /tmp/nav-release
python3 showcases/oceannavigation/check.py --mode debug --output /tmp/nav-debug
cmp /tmp/nav-{release,debug}/results.json
```

## From sound to a decision

```mermaid
flowchart LR
    A[Four surveyed anchors] <-->|probe and reply| R[Ranging radio]
    R -->|timestamped ranges| N[Navigator]
    S[IMU, DVL, depth] -->|20 ms latency| N
    N -->|UDP acoustic report| P[Peer cache]
    P -->|echo rejected| N
    N --> D[Berth decision]
    D --> V[Scorer]
    T[True motion] --> S
    T --> V
```

The local frame uses north, east and depth in metres. Convert INET's upward
Z once in each physical sensor and scorer. The body is level, facing north.
A gravity-corrected accelerometer, yaw gyro, compass, DVL and depth sensor
sample at 4 Hz. Synthetic Gaussian standard deviations are 0.002 m/s²,
0.001 rad/s, 0.005 rad, 0.01 m/s per component and 0.04 m respectively.
Forward acceleration has 0.004 m/s² bias and the gyro has 0.002 rad/s bias.
Compass and bottom-track velocity residuals correct those biases. The DVL
gain falls from 0.8 to 0.2 on loss of bottom lock. A missing depth at 15 s
leaves the inertial depth prediction in place. The controller starts with
the supplied launch position and velocity. It never reads mobility.

[The existing endpoint](../../src/ardora/applications/ranging/exchange/SyntheticRangingEndpoint.cc)
measures round trip from request transmission end to reply reception start,
subtracts the responder's measured turnaround and divides by two. Each
clock interval is divided by its configured rate. The radio propagates at
1,500 m/s and freezes the receiver at reply departure. Subtract half the
inbound flight time from the reported midpoint before comparing the moving
vehicle to the survey. A 40 µs one-way timing error gives 0.06 m range
noise. Add the configured fractional rate error times the range plus
turnaround distance, a 1 mm floor and motion error in quadrature. Clock
offsets of 250 and 600 ms and doubled turnaround still give errors below
10 µm. Correcting 2,000 ppm drift reduces maximum error from 77 to 0.82 mm.

[Navigation.h](../../src/ardora/applications/oceannavigation/Navigation.h)
moves the surveyed anchors into the frame of the oldest range using
estimated velocity. It differences squared ranges at measured depth and
solves the two horizontal coordinates by least squares. Shared reference
and depth errors are propagated once. A complete long-baseline (LBL) fix
replaces the predicted position so a correlated depth observation does
not shrink uncertainty twice. A missed reply leaves the prior fix to age.
Invalid geometry revokes it. Older timestamps, repeated IDs and delays
above 5 s are rejected.

[Array.h](../../src/ardora/applications/oceannavigation/Array.h) supplies
separate synthetic plane-wave element arrivals and relative phases. The
short-baseline test uses two perpendicular 2 m arms rotated 90 degrees.
The ultra-short-baseline test uses 3 cm arms at 12 kHz. Dividing a phase
difference by 2π times frequency recovers a delay only on the unambiguous
branch. Reject baselines at or above half a wavelength and reject missing
hemisphere information for either planar array. Both recover the known
(3, 4, 12) direction. These analytic array controls are separate from the
packet LBL estimate.

The second acoustic radio carries a 73-byte UDP payload. Version 1 precedes
64-bit origin and sweep ID, then binary64 oldest observation time, projected
position at submission and three marginal variances, all big endian.
The peer computes age at receipt using the common simulation clock, caches
increasing reports, and returns their original bytes. Echoes, repeats and
expired copies never enter the local filter.

## Limits and results

The synthetic capture sphere has radius 3 m. Allocate 1 m each to estimated
offset, displacement since observation at a 0.3 m/s approach bound and
the norm of the component uncertainty bounds. This gives a 3.33 s maximum
docking age. Each component bound uses 2.4 standard deviations, a nominal
joint 95% box under Gaussian marginal errors by the union bound. Reject yaw
errors above 10 degrees. The scorer separately checks physical containment.
This exercise models a level approach and geometric capture only.

Both builds produced byte-identical summaries for seed 51. Values below
use all 128 sensor deliveries before 32.1 s, including the initial period
without a fix. Coverage counts containment in the three-axis box. Availability
counts valid fixes no older than 5 s. P95 is the nearest-rank 3D error.

| Case | Mean horizontal m | Mean vertical m | P95 m | Coverage | Availability | Clearances |
|---|---:|---:|---:|---:|---:|---:|
| Exact | 0.0000011 | 0 | 0.0000016 | 100% | 98.4% | 17 |
| Noisy | 0.060 | 0.033 | 0.128 | 96.1% | 98.4% | 16 |
| Inertial | 0.720 | 0.015 | 1.915 | 100% | 0% | 0 |
| MotionDepth | 0.034 | 0.033 | 0.087 | 99.2% | 0% | 0 |
| Outage | 0.758 | 0.033 | 1.596 | 97.7% | 42.2% | 0 |
| Recovery | 0.413 | 0.033 | 1.508 | 96.1% | 64.8% | 18 |

With an accurate launch state and a straight track, motion and depth alone
had smaller errors than repeated noisy acoustic corrections. The measured
coverage describes one synthetic trajectory. Drift bounds and diagonal
covariance are engineering approximations. The ordinary runs showed zero
false clearances. Moving only the scorer's hidden position by 10 m changed
all 16 noisy clearances to false ones while every estimate and decision
stayed identical. That control tests information isolation. It contributes
no navigation performance evidence.
