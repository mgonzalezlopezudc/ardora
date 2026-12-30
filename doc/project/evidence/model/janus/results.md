# JANUS verification results

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS coverage](coverage.md)

## Annex D exchanges and optional legacy reception

On the working tree based on `ea273063` with INET `d32fbda99f` and
OMNeT++ 6.5.0, the [suite below](#chip-reception-observation-replies-and-repeat-chains)
passed **38 fixtures in each of debug and release**. These comprise 34
JANUS and gateway fixtures and four acoustic packet error fixtures.
The three additions exercise 25 application layouts in one unit run,
13 application exchanges and four reservation scenarios. The unit test
and exchange fixture were selected again after tightening rejection of
empty externally coded 011-04 text.

Run `python3 -B audit/janus/annex_vectors.py` from the repository root
to recalculate the eleven literal frames using field concatenation and
polynomial division. The other layouts rely on round trips and selected
field and size checks. These comparisons cannot independently establish
every bit position.

All seven [Annex D examples](../../../../../examples/janus/annex.ini)
ran in release mode. At 150 m, AcknowledgedChat recorded a positive ACK
at 7.8 s. FirstContact recorded address 1 at 10.1 s after a conflict on
address 7, with two packets received at each endpoint. Each remaining
example delivered one packet to the peer. See the [application limits](../../protocol/janus/standards.md#annex-d-applications)
and [offline waveform trials](../../../../../audit/janus/README.md#band-a-passband-checks)
before using these results for interoperability claims.

## Reservation expiry, complete codewords and acknowledged delivery

On the working tree based on `ea273063`, all 31 JANUS and gateway
fixtures passed in both debug and release with INET `d32fbda99f` and
OMNeT++ 6.5.0. To repeat this selection, use the command below without
the additional AcousticPer fixtures.

The [cargo loss probe](../../../../../tests/protocol/janus/JanusCargoLoss.test)
checked 50 consecutive decisions on each valid-baseline path. The
reservation ends at 8.98 s, inside the window ending at 9.0 s. That window
was busy and the one ending at 9.1 s was clear. This bounds expiry at
the observation cadence. The probe also matched the reply to its queued
packet and the clean delivery to its bytes and text.

The [wake probe](../../../../../tests/protocol/janus/JanusPhysicalWake.test)
observed detection at 2.375 s and a complete announcement at 3.875 s.
A 500 ms startup delayed readiness to 2.875 s, after the preamble
had begun. Following sleep, a lone tone, reversed suffix and 1 ns
interruption caused no detection. A subsequent intact sequence woke
the decoder at 14.175 s.

The [codec exchange](../../../../../audit/janus/README.md#independent-bit-and-symbol-exchange)
matched all six complete vectors. A coordinated permutation of later
cargo bits escaped the prefix test and failed both the new native test
and the external exchange. The clean software modem assumes known
chip timing. Direct third-party v4 modem interoperability remains open.

The [private relay experiment](../../../../../examples/janus/README.md#follow-an-acknowledgment-through-a-relay)
recorded one successful acknowledgment at 22.6 s in release run 0.
With a mismatched transaction ID it recorded two attempts and failure
at 80 s. The [six-run fixture](../../../../../tests/protocol/janus/JanusReliableChat.test)
also verified the complete route and text, one delivery after a lost
acknowledgment, successful arrival at the 11.3 s direct deadline and
failure when the deadline was 1 ns earlier. An invalid relay was
rejected separately. These outcomes use fixed routes and application
timeouts chosen for this experiment.

## Chip reception, observation replies and repeat chains

On the working tree based on ARDORA `9aad1438`, INET `d32fbda99f` and OMNeT++ 6.5.0, **33 fixtures passed in each of debug and release**. The selection consists of 29 JANUS and gateway fixtures and four acoustic packet error regression fixtures. The counts refer to files. Several files run multiple scenarios, including expected failures. The following command selects the current suite, including subsequent additions. Run it from the repository root in Bash after building each mode.

```bash
source setenv
for mode in release debug; do
    MODE=$mode tests/run-test --jobs 5 tests/{unit,module}/*Janus*.test \
        tests/protocol/janus/*.test tests/protocol/maritime/MarineJanusGateway.test \
        tests/{unit,module}/*AcousticPer*.test
done
```

The [fixture ledger](coverage.md#assertion-review) describes the comparisons. With the injected baseline arriving at 0.2 s, its last chip ends at 1.3 s. A 7.68 s reservation therefore expires at 8.98 s. An interferer covering the 500 ms cargo prevents delivery but leaves the peer busy at 4.2 s. Changing the baseline CRC instead lets the peer depart at 4.2 s. The clean control delivers the text and retains the same reservation.

Two equal-power JANUS signals with simultaneous starts defeated acquisition. Delaying the competing transmission by one chip still left two shared preamble slots, at zero-based indices 14 and 25. At two chips of delay, the preambles shared no simultaneous slots and the receiver delivered the first packet intact. This comparison fixes sender access and uses a receiver that requires the complete preamble. It measures the effect of this hopping sequence and timing, without estimating a collision probability.

Three [example runs](../../../../../examples/janus/README.md#follow-a-complete-exchange) used release mode, run 0. The requester in `Observations` received selection 9 at 10.9 s. The receiver in `ChatWake` recorded one detection, one delivery and no sleeping drops. The buoy in `RepeatChain` recorded three deliveries.

The [synthetic control](../../../../../audit/ocean/calibration/janus-field.md#export-a-qualified-predictor) reproduced the stored holdout report. Its exported table and metadata loaded in a release-mode 150 m link with a 2.2 nW reference transmitter and −90 dBm sensitivity. One attempted reception succeeded. This checks file compatibility only. The six separate release receiver references passed, including 1,022, 5,011 and 8,994 failures in 10,000 attempts each at fixed probabilities 0.1, 0.5 and 0.9. The [acceptance intervals](../../qualification.md) apply to synthetic sampling. No field fit was performed.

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
