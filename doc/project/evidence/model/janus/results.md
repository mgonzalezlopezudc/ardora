# JANUS verification results

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS coverage](coverage.md)

## Packet version 4

Both debug and release passed the [17 fixtures](coverage.md) on the working tree based on ARDORA `c80677977056`, with INET `fc85ff93b4e1` and OMNeT++ 6.5.0. Each mode selected **134 runs**, including eight expected initialization errors in JanusNodeInvalidApplication_1. Each fixture without a run range counts once. The total excludes the example runs below. The JANUS checks use explicit exceptions in both modes.

The 256 durations match the seconds columns in the [pinned publication](../../protocol/janus/standards.md). The [generator](../../../../../tests/protocol/janus/generate-reference.py) independently produces the three packet vectors. The receiver tests protect the single predicted interval [721, 722.1) s at index 35. They also show that version 3 and 15 packets with valid CRCs create no occupancy.

## Example observations

Run 0, 30 s, 150 m vertical separation, 1,500 m/s propagation. Both modes gave the same radio departures and application delivery times. The buoy originated no traffic.

| Configuration | Departures (s) | Delivery completions (s) |
|---|---|---|
| PointToPoint | 2.2, 7.2, 12.2, 17.2, 22.2, 27.2 | 3.4, 8.4, 13.4, 18.4, 23.4, 28.4 |
| AdaptiveBackground | Same six departures | Same six deliveries |
| SingleRepeat | 2.2, 11.2 | 3.4, 12.4 |

The five [wake showcase](../../../../../showcases/janus/check-wake.py) checks also passed in each mode. The [gateway showcase](../../../../../showcases/maritimegatewayjanus/README.md) delivered two unique observations and 18 payload bytes to shore for every seed from 0 to 4 in each mode. These runs are separate from the native fixture counts.

A temporary release copy of JanusBaselineFormat expected version 3 when decoding the version 4 vector. It failed on the changed comparison, confirming that this check remains active with release libraries.

## Reproduction

Build both modes as described in the [README](../../../../../README.md). With OMNeT++ and INET active, run each file separately from the project root. Compare the radio and application events in the example output with the table.

```bash
set -e
logs=$(mktemp -d)
for mode in debug release; do
    for fixture in tests/{unit,module}/Janus*.test tests/protocol/janus/*.test tests/protocol/maritime/MarineJanusGateway.test; do
        MODE=$mode tests/run-test "$fixture" > "$logs/$mode-${fixture##*/}.log" 2>&1
    done
    for config in PointToPoint AdaptiveBackground SingleRepeat; do
        (cd examples/janus && ../../bin/ardora --"$mode" -u Cmdenv -c "$config" -r 0 --cmdenv-express-mode=false --result-dir="$logs/$mode-$config") > "$logs/$mode-$config.log" 2>&1
    done
done
```

The local run used temporary logs under `/tmp/j4/`, named `MODE-FIXTURE.test.log` and `MODE-CONFIG/out`. They are disposable. These tests establish simulation behavior for the selected inputs. They provide no field or hardware measurements.
