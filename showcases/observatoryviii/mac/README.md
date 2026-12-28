# Observatory VIII: competing acoustic sensors

This experiment compares seven packet-level stacks on the same dimensional
acoustic medium. For each of 8, 16, 32 and 64 sensors, each sensor offers two
identified 32-byte readings at 4750 and 4810 s. All sensors offer at the same
times, deliberately creating a synchronized contention stress case. The sink
ACKs unique and duplicate readings. Application queues hold eight readings;
ACK timeout is 300 s with up to four attempts. Deadline success means first
receipt within 300 s of the offer, divided by all offers, including unfinished
and overflowed readings. Receipt delays count first deliveries only. The radio
energy integral includes every radio from 0 to 6000 s; it includes startup,
idle and sleep, but excludes CPU, battery conversion and mobility.

The sensors are equally spaced on a 38 m radius ring, 50 m below the sink;
sound speed, bit rate, radio power and noise match the VII comparison. The
first offer follows the longest R-MAC setup (4290 s at 64 sensors) and its last
first listen phase (128 s). The [run record](../../../audit/ocean/viii/mac/README.md)
reports independent pre-offer schedule checks, results, failures and limitations.
One seed is a demonstrator, not an estimate of field performance. Offered
identities and times match, but random channel outcomes are not paired by equal
seeds.

ALOHA, binary-tone access and Slotted FAMA use the existing native interfaces;
Distance adds VII's application-layer DACAP-inspired negotiation over ALOHA;
TDMA uses one 1 s slot per station. Native R-MAC uses one setup slot and a
2 s phase per station; the setup slot is 4, 6, 11 or 22 s for 8, 16, 32 or 64
sensors, respectively. It is the next whole second above the 200 ms propagation
allowance plus one 320 ms control and one tick per station. UWAN uses the VII
local IPv4 adaptation of native UWAN, with one 2 s phase per station. Each
scheduled profile's cycle grows with the number of stations. Wire sizes, control
airtime, setup, MAC retries and sleep differ: the outcome compares configured
stacks rather than an isolated access algorithm. Distance uses an assumed
control airtime, binary tones cannot count arbitrary contenders, FAMA uses
private frames and ideal shared slots, R-MAC is a selected reservation subset,
and UWAN's IPv4 DATA is broadcast and filtered by IPv4. None establishes
published protocol conformance or interoperability. The [VII description](../../observatoryvii/mac/README.md)
and [mechanism evidence](../../../audit/ocean/viii/mac/README.md) give the
specific limitations.

From the root, activate the configured OMNeT++ and INET installations and
build ARDORA in release mode. The build must include the R-MAC setup
initialization correction; INET must already be built in the same mode.

```sh
source ./setenv
make MODE=release -j2
python3 showcases/observatoryviii/mac/benchmark.py --jobs 2 \
  --output /var/tmp/ard8-access-run
python3 showcases/observatoryviii/mac/verify_receipts.py /var/tmp/ard8-access-run/Tdma-8-0
python3 showcases/observatoryviii/mac/readiness.py --matrix /var/tmp/ard8-access-run \
  --output /var/tmp/ard8-access-readiness
python3 showcases/observatoryviii/mac/controls.py --matrix /var/tmp/ard8-access-run \
  --output /var/tmp/ard8-access-controls
```

Each output must be fresh. The runner builds an isolated plugin; it does not
replace the project library. `--build` can select an isolated ARDORA build. `--profiles`, `--counts`, and `--seeds` select
runs. Each run keeps its exact command, log, scalar and vector results; the
manifest identifies sources and binary hashes. A failed simulation or
recording check is a row with an error and causes a nonzero exit; it is not a
zero result. For successful runs, the checker requires all offers to equal
acknowledged + failed + overflow + queued, unique deliveries to lie between
ACKs and offers, per-source deliveries to sum to sink deliveries, delay-vector
lengths to match counts, and exactly one power vector per data radio and, in
Tone, per tone radio. It checks each source's effective offer parameters and
compares each receipt timestamp minus recorded delay with one of the common
offer times. The independent receipt checker performs the same cross-check;
it cannot identify a sequence beyond the sink service's own validated
source/sequence decoding. The CSV stores each sensor's deliveries and the
Jain index over those counts; zero total deliveries leaves the index undefined.
