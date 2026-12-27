# Observatory VI backhaul abstraction

`obvi::Backhaul` models a surface gateway's store and forwarding decisions after an AUV has delivered an observation to it. `submit` is that handoff, not an acoustic transfer; `flush` returns the observations received at shore during the current 20-minute slot. It is a deterministic, slot-level campaign approximation, not an execution of ARDORA's BP agent, VDES radio, satellite orbit, convergence layer, acknowledgements or underwater network. It does not establish end-to-end protocol interoperability or predict radio performance. The separate codec test below validates actual BPv7 encoding and decoding but is not on the campaign path.

Each observation is identified by its site and sample tick, irrespective of vehicle or bearer. The first submitted copy supplies `hot`; later copies are ignored, including after delivery, expiry or overflow. The model accepts vehicle IDs 0–31, sites 0–2047, and sample ticks 0–26279. Calls submit observations no later than their next flush, and flushes must run consecutively from zero after all submissions in that slot. A sample at tick `t` may be received through tick `t+8`; at `t+9` it expires before service. An already stale first submission also increments `expired` once. The sample deadline never restarts at the gateway or on bearer selection.

The gateway holds at most 8,192 observations in FIFO order. Full-queue losses increment `dropped`; `pending`, `expired`, `dropped`, `vdes` and `satellite` count unique observations, so accepted unique offers reconcile to delivery plus expiry plus drop plus pending. At each flush, expired entries are removed even if sample timestamps arrived out of order. Service then takes the oldest remaining entries, first through terrestrial VDES and then satellite, and delivers each selected observation immediately in that slot. Both counters count shore receipts, not radio transmissions or acknowledgements. Duplicate suppression uses one bit per site and campaign tick, approximately 6.4 MiB.

The following are **scenario assumptions**, not measured links or VDES guarantees:

| Resource | Slot-level allocation |
|---|---|
| Terrestrial | 320 complete observations per slot, except eight consecutive slots per 144-slot cycle when unavailable |
| Satellite | 240 complete observations per slot for two consecutive slots per six-slot cycle |
| Phase | Seed selects a phase for each calendar; a pass represents available aggregate service, not a computed orbit |

Service capacities are in observations rather than bytes. The codec example's 32-byte payload produces a 96-byte bundle with its chosen endpoints and fields; other endpoint names and integer lengths change the size. The capacities do not model framing overhead, radio contention, propagation, partial transfers or failure after selection. A seed is a reproducible calendar offset, not a random loss process. These choices support load, disruption, failover and sensitivity experiments, but require calibration before drawing operational conclusions. No capacity is reserved for hot records.

## Checks

From the repository root, the standalone check uses no simulation libraries:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -Isrc showcases/observatoryvi/backhaul_test.cc -o /tmp/obvi-backhaul-test
/tmp/obvi-backhaul-test
```

It checks duplicate copies, immediate satellite fallback, terrestrial preference, FIFO across a capacity boundary, the last valid and first expired slots, queue overflow and conservation under sustained overload. For this checkout, the separate codec test was built and run against the existing release libraries with:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Isrc \
  -I"$INET_ROOT"/src -I"$(dirname "$(dirname "$(command -v opp_run)")")/include" \
  showcases/observatoryvi/backhaul/codec_test.cc -Lsrc -lARDORA \
  -Wl,-rpath,"$PWD/src" -o /tmp/obvi-codec-test
/tmp/obvi-codec-test
```

The codec test compares a literal reference wire image already maintained in `tests/unit/BundleEncoding_1.test`, checks a 32-byte payload and identity round trip, corruption rejection and BP lifetime expiry. This is a local codec check, not an independent peer or bearer interoperability test. BP lifetime handling in the codec includes the final millisecond at creation plus lifetime; the observation deadline above is separately exclusive, so the aggregate model expires at the start of slot `t+9`. The fixture does not test the BP agent's Bundle Age handling or retained copies.
