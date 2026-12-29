# ARDORA second candidate qualification

A TCPCLv4 peer can start a transfer while the local endpoint is
terminating the session. Both builds now refuse the transfer and its
queued segment with reason 0x06 without admitting payload. The
[protocol review](../phase-b/README.md) traces the original failure
and distinguishes the improved comparisons from the 24 remaining
test opportunities and the limits of the configured models.

## Hosted verification

All eight jobs in [run 52581824389](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52581824389)
passed on `45f3bb83`, which adds the archive checksums to the frozen
candidate. Release and both debug shards ran the regular native suite.
The contact checks, Observatory XII and ordinary mutation checks ran
once per mode. The scheduled satellite campaign and extended mutations
were outside this push. The local results below include the three
additional resilience fixtures per mode.

## Native results

The [fixture record](fixtures.csv) identifies the library used for each
passing result. All 445 release fixtures passed against the rebuilt
library. In debug, 104 passed against the rebuilt library and 341
unaffected fixtures passed against the earlier library at the
`0754e9f4` source baseline. The intervening typography update did not
change simulation code.

| Selection | Release passes | Debug passes |
|---|---:|---:|
| Unit | 47 | 47 |
| Module | 92 | 92 |
| Protocol | 303 | 303 |
| Resilience | 3 | 3 |
| Supplementary TCPCL negotiation cases | 8 | 8 |
| Supplementary TCPCL wire peer cases | 8 | 8 |

The protocol change emerged during testing. The initial release batch
generated 49 cases before the run list grew to 50, which produced an
out-of-range error. Regenerating the fixture exposed the actual defect.
Case 49 timed out with the original library in both modes. All 50
cases passed after rebuilding. The targeted reruns in each mode covered
all 27 DTN fixtures plus the strengthened AIS Class B SO and VDE-TER
acknowledgement-loss checks.

Local process interruptions required resuming the outstanding fixtures.
The record reconciles filenames and zero exit codes with the runner's
pass counts, excludes skipped runs and counts each fixture once per
mode. To repeat both complete suites with OMNeT++ 6.5.0 and INET 4.8.0,
build both modes as described in the [installation guide](../../README.md)
and run from the project root.

```sh
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py native resilience --batch \
        --mode "$mode" --jobs 3 --output "$work/$mode" || exit 1
done
```

All six release receiver references passed. The three synthetic error
counts fell inside their declared intervals and each propagation value
was within 0.0005 dB of its reference. These checks cover model
consistency. The offline standards, model, project and showcase checks
also passed. The manual includes the NED and C++ references. The
warning chapter was checked at desktop and phone widths.

## Research checks

The [native research commands](../../tests/maritime/README.md#reproduce-native-research-results)
reproduced nine contact scenarios in each mode. Both modes detected
the two new injected faults, which prolonged a veto by one tick and
changed the forecast threshold comparison. The complete extended
fault set remains a scheduled check.

The [placement study](../coexistence/placement/README.md) compared
1,728 native passes and four additional receiver controls. The original
576 release trials reproduced all 90,940 events with the published
hash. The two-satellite calculation projects interference from the
recorded schedule. The results archive includes a replay script for
the five traces.

Both modes produced identical [Observatory XII](../ocean/xii/README.md)
packet histories and outcomes across eight synthetic scenarios. The
[measured comparison](../ocean/heldout/README.md) separately evaluates
link availability and legacy notification timing. Neither study
calibrates a JANUS v4 receiver or measures modem energy. These research
runs used the libraries available before the TCPCL correction and do
not exercise TCPCL shutdown.
