# Long maritime simulations

Run these checks when changing slot renewal, service deadlines, bundle storage or gateway recovery. The three simulations cover 42 **simulated** hours. Each runs in a separate process.

From the ARDORA root with [INET and OMNeT++ configured](../../README.md#prepare-inet-once), run

```bash
source ./setenv
make -j4 MODE=release
python3 tests/maritime/maritime.py resilience --mode release --jobs 3
```

The runner prints the output directory. It records the build in `environment.json`, the verdicts in `resilience.log` and per-fixture wall times in `resilience.jsonl`. A missing, skipped or failed fixture fails the campaign. For a debug build use `MODE=debug` and `--mode debug`.

The [verification workflow](../../.github/workflows/verification.yml) runs the release campaign on Mondays at 03:37 UTC. A manual dispatch can also select `resilience`. Look under `resilience/` in the release artifact. The regular `native` and `all` selections exclude these runs.

## AIS position renewal over 24 hours

[AisDay](AisDay.test) keeps a Class A ship 1,200 m from an active shore station. The ship is stationary with navigation status zero. Its nominal reporting interval is 375 slots, or ten seconds. The [shared observer](../protocol/ais/ClassAReportingProbe.h) follows the original schedule on alternating channels. It checks each position transmission against its advertised slot, the timeout countdown and the matching shore receipt. A simultaneous shore transmission explains a silent receiver.

At least one later shore reservation must displace an advertised position. The ship can move within its selection window, but the replacement must still renew its position. With the earlier scheduler, seed 5 produced a Message 3 at 7,561.333 s. It announced a voyage report in place of the position renewal. The corrected scheduler keeps the renewal in Message 1. The test also requires all 239 scheduled voyage reports.

## Terrestrial VDE access over six hours

[VdeTerRenewal](VdeTerRenewal.test) leaves the vessel running through twelve 30-minute cycles. The shore advertises a bulletin valid for 24 minutes. The test restarts the shore station between cycles to issue a fresh bulletin. It does not assume that repeating an old bulletin extends its lifetime.

* At 90 and 1,000 seconds into each cycle, the ship requests an addressed transfer. The observer follows the request, grant, data in the granted frame and logical channel, acknowledgment and socket result. The shore application must receive the original sequence byte once.
* At 1,500 seconds, the bulletin has expired. The ship must request access on the autonomous upper band. The request expires after ten seconds without a grant or delivery.

Across the run, 24 transfers succeed and 12 expire. A stale grant, missing request or duplicate completion fails the test.

## Gateway and delay-tolerant delivery over twelve hours

[DtnGatewayRecovery](DtnGatewayRecovery.test) repeats the following three-hour cycle four times. Each observation expires 4,400 seconds after creation. Local admission to the delay-tolerant network (DTN) takes 30 seconds to report back to the gateway. The gateway bundle store holds one live record.

| Record in each cycle | Expected outcome |
|---|---|
| First | Admitted while disconnected. Expires before the first contact. |
| Second | Refused because the first record still occupies the store. |
| Third | Sent directly over UDP while the receiving application is stopped. The gateway receives a socket error. |
| Fourth | Admitted after the first expires. Waits 3,480 seconds for the gateway contact. The relay sends it twice. The destination bundle agent suppresses the second copy. |
| Fifth and sixth | Sent directly over UDP after the receiver restarts. Both must arrive. |

The probe compares original bytes and delivery order at both sinks. It expects four unique DTN deliveries and eight direct deliveries. The final scalar checks also require four suppressed duplicates, no outstanding admissions or stale results, an empty gateway queue and empty bundle stores at all three nodes.

The fixture keeps packet and queue events but skips periodic queue and UDP data rates, Ethernet throughput and Ethernet utilization, including the corresponding MAC histograms. At one sample per 100 ms, those 45 vectors would record 19.44 million samples across the twelve hours, mostly while the links are idle.

These deterministic scenarios exercise protocol state and application delivery under specific contact and failure schedules. They do not measure memory leaks, field reliability or recovery from arbitrary physical link faults.
