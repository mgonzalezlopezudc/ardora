# Cooperative sensing over live links

These controlled simulations exercise moving-anchor localization, sharing
measurements between neighbours, two simultaneous instrument channels, and
management transactions. Run both builds from an activated checkout:

```sh
python3 showcases/cooperativesensing/check.py --mode release --output /tmp/cooperation-release
python3 showcases/cooperativesensing/check.py --mode debug --output /tmp/cooperation-debug
```

Choose fresh output directories. Each case retains its simulation log and
OMNeT++ results; `results.json` records the assertions, mode and ARDORA
library hash. Seed set and run number are zero. The checker verifies normal
termination and compares packet observations, independent geometry and
instrument identity. The values below are deterministic scenario results,
not ocean calibration or a statistical performance estimate.

## Moving anchor

A mobile beacon moves at 2 m/s from (0, 0, −10) toward (10, 0, −10) m.
Three further beacons are stationary. Each sends position and time over the
acoustic medium; the localizer converts arrival delay into distance and uses
fresh reports to estimate the stationary vehicle at (8, 12, −18) m. Fourteen
fixes agree within 2 micrometres with this independent coordinate. Moving the
fourth beacon into the common z = −10 m plane makes the geometry ambiguous;
the localizer supplies no fix. This uses the existing
[one-way ranging model](../maritimecooperation/OBSERVATIONS.md), including
synchronized clocks and calibrated 176 ms serialization delay. A moving
beacon reports its own position; this is not uncertainty-aware multi-vehicle
fusion, and no clock or position noise is modeled.

## Neighbour exchange and loss

Three stationary nodes at x = 0, 10 and 20 m sample 10, 22 and 30 and
pass timestamped positions and readings around a directed acoustic ring every
two seconds. Each node reconstructs the field at the unsensed x = 5 and
15 m points. It linearly interpolates between the nearest fresh samples on
each side and withholds an estimate when a target is outside the available
positions. Age is measured from acquisition, with an exclusive five-second
limit. Coverage counts the two target points estimated at each send or receive
event; the application does not consult the reference field.

The independent reference is the piecewise linear curve through the three
station values, giving 16 and 26 at the two targets. With all stations fresh,
each node reconstructs both exactly. When exchange is disabled, no node has
brackets for either point. A noise burst from 4 to 8 s causes fewer packet
receptions and degrades reconstruction before recovery: some nodes lose a
target entirely; one retains the two outer positions and can estimate both,
but misses the middle bend by 1 unit at each point. This distinction between
coverage and accuracy matters: a complete interpolation can still be wrong.
The checker compares each emitted estimate to the independent reference and
checks restoration; a one-second age limit supplies a further freshness
control. All comparisons retain the same readings, positions and schedule.

This simple bounded cache trusts peer contents, uses fixed synthetic readings
and a one-dimensional interpolation. It has no security, retransmission,
measurement uncertainty or periodic expiry event; coverage is scored at sends
and receptions only. It is not a calibrated ocean field estimator.

## Simultaneous instruments

One station has two independent sensor applications. Both acquire at 0, 5,
10, 15 and 20 s; salinity and chlorophyll use distinct source identities,
unit codes and ports. Their common radio sends the second report one slot
later. Both gateways receive the exact bytes emitted by their source, and
both shore sinks accept five records. Pointing the chlorophyll sink at the
salinity unit instead makes it reject all five as malformed, while the
salinity channel still accepts five. The readings are synthetic and there is
no chemistry or sensor cross-calibration model.

## CoAP across wired and acoustic links

A shore client sends CoAP Confirmable requests to a buoy bridge over Ethernet.
The bridge sends local OC-v1 commands across the acoustic interface to the
managed sensor and translates replies into CoAP acknowledgements. The sequence
reads 5000 ms, requests 2000 ms, attempts to write read-only status, and
reads 2000 ms. Response codes are 2.05, 2.04, 4.05 and 2.05; the sensor
changes interval once and samples at 0, 5, 10, 12, 14, 16, 18 and 20 s.

In `MismatchedRead`, the bridge swaps the message IDs and tokens of the
two GET responses. The client accepts only the replies to requests 2 and
3. A plausible value alone cannot complete the pending request.

The wire subset uses the [CoAP message, token and option format](https://www.rfc-editor.org/rfc/rfc7252#section-3)
and [GET and PUT method codes](https://www.rfc-editor.org/rfc/rfc7252#section-5.8).
The bridge supports only one in-flight request, a single Uri-Path option,
GET `/status`, PUT `/interval-ms` and the read-only status refusal. It
requires a short decimal text payload with format zero. It has no timeout,
retry, duplicate suppression, authentication, discovery or general CoAP
option parser. Unsupported requests are ignored. The client is a fixed test
script. This is a networked experiment, not a general CoAP endpoint or an
ISO/IEC 30142 conformance claim; the local resources and OC-v1 mapping are
explained in [management replay](../livingocean/management.md).
