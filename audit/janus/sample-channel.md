# JANUS sample channel import

`JanusSampleChannel` accepts a real, causal, time-varying passband impulse
response as UTF-8 CSV with the exact header `time_s,delay_s,gain`. Each row is
one dimensionless amplitude coefficient. Group rows by strictly increasing
snapshot time, and list the same strictly increasing, nonnegative delay grid
in every group. A file with one snapshot gives a time-invariant channel. The
channel linearly interpolates coefficients at the **output** sample time and
holds the first and last snapshots outside the file's time range. It reads a
delayed input sample by linear interpolation, treating samples before the
buffer as zero. Delay interpolation can attenuate high-frequency signals;
for 48 kHz JANUS samples, a delay grid at exact 1/48000-second intervals
avoids that additional interpolation. The caller must append at least
`ceil(sample_rate * maximum_delay)` zero samples to retain the complete tail.
The channel processes whatever is in the buffer, so apply it to the signal
before adding receiver noise. Gains can be negative and are not normalized.

## Blue measured estimates

`blue_to_sample_channel.py` converts a window of Blue v1 channel estimates for
one hydrophone to this format. It restores the tracked phase and delay at each
snapshot, interpolates the measured complex baseband taps, resamples the delay
axis, and translates the real passband response to 11.44 kHz by default. It
adds a fixed causal delay, printed at conversion, to accommodate tracked
advances and the resampling filter. The CSV's time values remain on the
measured receiver clock; set the simulation's first sample time accordingly.
The converter requires `h5py`, NumPy and SciPy.

For example, from the checkout root, with the Blue files and the Python
packages available locally:

```sh
python3 audit/janus/blue_to_sample_channel.py out/janus-replay/blue_1.mat \
  out/janus-replay/blue_1_sample.csv --start 0 --duration 0.02 \
  --snapshots-per-second 100
```

This produces three snapshots of 1,947 taps and reports an added delay of
0.0039936 s for the local Blue 1 file. This short example verifies conversion;
it is not a validated packet replay. Choose a window long enough for the
simulation and a sufficiently high snapshot rate to resolve the channel's
phase and delay changes. Linear interpolation between sparse snapshots can
materially change the channel. The converter does not claim numerical
identity with the library's sample-by-sample replay, whose interpolation and
resampling differ. Compare against that replay before using a converted
channel for a quantitative study.

The Blue estimates are normalized and measured around 13 kHz, not at JANUS
Band A; translation assumes the baseband response transfers to that band.
They do not supply absolute path loss or measured JANUS packet performance.
See [measured-results.md](measured-results.md) for the source, license and
experimental limitations. A single imported file describes one channel
applied to the mixed signal, rather than distinct links or hydrophones.

## Reproduce the native import checks

After downloading the two records as described in [measured replay](measured-results.md),
run from the configured checkout root. The example uses zero clock offset so
the delay grid matches the nominal sample period. Its 90 ms tail covers the
longer 87.33 ms filter. Inspect the receiving application's count in each run.

```sh
dir="$PWD/out/janus-replay"
for record in 1 2; do
    csv="$dir/native-$record.csv"
    OPENBLAS_NUM_THREADS=1 PYTHONPATH="$dir/h5py" python3 audit/janus/blue_to_sample_channel.py \
        "$dir/blue_$record.mat" "$csv" --start 2.25 --duration 1.3 --snapshots-per-second 100
    (cd examples/janus && ardora --release -u Cmdenv -c ContinuousSamples -r 0 \
        --sim-time-limit=4s --result-dir="$dir/sim-$record" \
        "--*.radioMedium.propagation.tailDuration=90ms" \
        "--*.node[1].radio.receiver.sampleChannelFile=\"$csv\"" \
        "--*.node[1].radio.receiver.sampleClockPpm=0")
    grep -F baselineReceived:count "$dir/sim-$record"/*.sca
done
```
