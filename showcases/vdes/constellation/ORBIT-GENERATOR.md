# Orbit and contact generator

A satellite comes into view in the last few seconds of a minute. Does the
ship still have time to send? Find that minute in the bulletin schedule the
generator builds from orbital positions. Match the selected spacecraft to
its ground contacts before predicting an arrival ashore.

Run `python3 generate_leo_pass.py --duration-s 86400 > generated.ini` and
merge the output into a configuration that supplies the showcase's remaining
settings. `--help` lists the inputs. The output sets the satellite count,
trajectory, bulletin schedule, controls, simulation epoch and ground contacts.

The optional `--policy quality --quality-csv rates.csv` ranks visible
satellites by predicted rate in each complete minute. The CSV header is
`satellite,minute_start_s,rate_bps` with a zero-based satellite index.
Supply one finite nonnegative rate for every satellite and minute. Ties
favor the lower index. These are forecasts supplied by the experimenter.
When every visible satellite has zero predicted rate, no satellite is selected.
The output is still a schedule, and the simulator determines reception,
acquisition and service completion separately.

```text
  Sampled visibility ─┐
                      ├─> Select one satellite each minute ─> ARDORA bulletin schedule
  Predicted rates ────┘                                      └─> Actual MAC and shore receipt
```

In the release control, a two-satellite 240 s quality schedule with a
constant 100 bit/s prediction delivered one observation to the shore
sink. A unit test independently switches from satellite 0 to satellite 1
when their predicted rates cross. A forecast does not change a radio's
physical bitrate or model in-flight handover.
It does not position the ships: configure them consistently with the ground
latitude and longitude used for prediction.

For a complete pass, use the [release build](../../../README.md#build-ardora)
and run from this directory.

```sh
config="$(mktemp --suffix=.ini)"
printf 'include %s/omnetpp.ini\n\n[Config GeneratedPasses]\nextends = ConstellationObservation\n' "$PWD" > "$config"
python3 generate_leo_pass.py --num-sats 4 --duration-s 3600 >> "$config"
ardora --release -u Cmdenv -c GeneratedPasses "$config"
rm "$config"
```

The default equatorial ground coordinates match this example's ships. Its one
observation is generated at 64 s; the default sampled schedule includes a
satellite 0 window and a ground contact that permit delivery. Supplying
`--ground-contacts ''` creates no contacts, and the admitted bundle expires
without delivery. The generated windows do not adapt the observation source's
time or the satellite receiver assignment for other input scenarios.

The circular model is a two-body spherical-Earth approximation, not an
operational orbit prediction. The default phase and ascending node are simple
scenario choices. Optional `--tle-file FILE --start-utc 2026-01-01T00:00:00Z`
uses the separately installed Python `sgp4` package, one satellite per TLE pair.
Its TEME-to-Earth-fixed rotation uses GMST with UTC as an approximation for
UT1 and omits polar motion. The ground station is on a spherical Earth; it does
not use the showcase's WGS84 ellipsoid. TLE age and propagation error are not
assessed.

The generator tests visibility every `--sample-step-s` seconds. The first and
last visible samples bound the estimated pass. A short pass can fall entirely
between samples. The generator cannot establish continuous visibility between
two samples.

Only full simulation minutes inside those bounds qualify. For each minute the
policy selects one satellite. A tie goes to the lower index. `elevation`
compares angles above the horizon at the midpoint. `remaining` compares the
time to the last visible sample. `capacity` multiplies that time by the
assumed rate in `--rates-bps`. `delay` selects the smallest assumed
`--delays-s`. The rates and delays are inputs to the policy.

The generator combines adjacent minutes assigned to the same satellite into
one bulletin and numbers each satellite's bulletins separately. The MAC
compares the nominal slot time with the advertisement and expiry times.
For example, when one pass ends at 60 s and another begins there, the
incoming satellite sends the first fragment at 59.998 s. The 2 ms radio
lead leaves the assignment of the 60 s slot unchanged.

A ship can acquire the new satellite only after receiving all six fragments,
about 2.4 s into the minute. The slot at time zero would require transmission
before the simulation starts, so the first opportunity is at 60 s. A pass
confined to the first minute cannot provide service in this setup.

The default ground-to-shore contacts are the union of selected satellite
windows, solely as a scenario assumption. This Ethernet link is independent of
satellite visibility. Use `--ground-contacts 10:20,40:90` to provide its own
simulation-time windows, or `--ground-contacts ''` for no windows. Overlaps
and touching windows are merged to meet the CLA's contact constraints.
