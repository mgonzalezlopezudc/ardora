# Live DBR during anchor loss and clock mismatch

The anchor starts replying again. The relay has a fresh depth estimate. Is
it safe to forward on the strength of that fix? Vary anchor availability
first. Then change the clock that measures the turnaround interval and
trace the effect on forwarding.

The separate [adaptive networking study](NETWORK-STUDY.md) explores in-run
access decisions, relay selection and clock estimation with synthetic event
inputs. Its results are analytical and independent of the ARDORA configurations
described below.

The [clock calibration experiment](CLOCK-CALIBRATION.md) uses two actual
ranging exchanges per anchor to estimate a responder clock-rate mismatch.
It includes matched controls for an incorrect configured rate and a
drifting responder oscillator.

This experiment reuses the ranging and depth-based routing (DBR) network in
[underwaterranging](../../underwaterranging/README.md). One fixed beacon stops
and then restarts. During that gap the relay can lose its position estimate.
Compare `Baseline` with `Hold` to see what happens if the relay keeps up to
eight readings while waiting for a usable position.

`ClockBias` and `ClockBiasHold` repeat the comparison with a clock mismatch.
The device requesting a distance assumes that every responder clock runs at
1.01 times the nominal rate. All responder clocks actually run at the nominal
rate. The 1% mismatch tests sensitivity to an assumed error. It comes from the
experiment design.

Run all four configurations with the same ARDORA build and seed. The underlying
recorder writes ranging, estimate, and packet events to CSV. Results depend on
the simulated survey offset, topology, and observation times; they do not
measure a calibrated estimator uncertainty or establish deployment performance.

After [building ARDORA](../../../README.md#build-ardora), run from this directory.

```sh
result_dir=$(mktemp -d)
for config in Baseline Hold ClockBias ClockBiasHold; do
    ardora -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
```

A release-mode run using OMNeT++ 6.5.0, seed 0, and the 10 s horizon gave:

| Configuration | Offered | Relay forwards | Sink deliveries | Still held at 10 s |
| --- | ---: | ---: | ---: | ---: |
| Baseline | 4 | 2 | 2 | 0 |
| Hold | 4 | 4 | 4 | 0 |
| ClockBias | 4 | 0 | 0 | 0 |
| ClockBiasHold | 4 | 0 | 0 | 4 |

The two observations missed by Baseline arrived without an estimate; Hold
forwarded them after a subsequent fix. Under the clock mismatch no usable
fix appeared during this horizon: estimator events reported insufficient
observations or residuals exceeding the configured threshold. Holding alone
could not forward those observations. The four retained records had not
reached their 30 s lifetimes when the run ended. These counts describe one deterministic synthetic run,
not an estimate of reliability under deployment conditions.
