# Does the VDES model miss the same bursts as the receiver?

A model and a field receiver can both lose half their packets yet
disagree about which ones arrived. In the **synthetic** open-water
example, six transmissions were eligible for comparison. Four have
both observations. The model and receiver agree on one success and one
failure. They disagree twice. The packet error rate (PER) on each side
is 50%, and so is the fraction of pairs with different outcomes.

Run the example from the ARDORA root with Python 3.11 or later. No
simulation libraries or external Python packages are needed.

```bash
cd showcases/maritimecoast/field
python3 compare.py synthetic > /tmp/ardora-vdes-comparison.json
python3 -m unittest -v test_compare
```

All example rows are invented. The output checks matching and arithmetic.
It provides no evidence about radio performance at sea.

## Prepare a campaign directory

Use the [example inputs](synthetic/) as templates. The input format is
local to ARDORA. [IALA G1193, edition 1.0](https://www.iala.int/product/g1193/),
§§5.1, 6.1 and 8.2–8.4, informed the comparison of signal levels, the
metadata and the traceability of samples. Keep raw samples, route tracks,
calibration records and extraction settings alongside your campaign.

| File | What to provide |
|---|---|
| [campaign.json](synthetic/campaign.json) | Set `kind` to `field` or `synthetic`. Identify the measurement source, receiver calibration and sensitivity, antennas and heights, effective radiated power, bandwidth, route and conditions, and how the clocks align. For a simulation include its revision, configuration, run number, seed and observation window under `model_run`. |
| [opportunities.csv](synthetic/opportunities.csv) | One row for every actual transmitted burst and intended listening receiver. Construct this list independently of successful decodes. Assign a route or environmental group in `stratum` before comparing outcomes. |
| [model.csv](synthetic/model.csv) and [measurements.csv](synthetic/measurements.csv) | One row per observed opportunity on each side. Set `decoded` to 1 for successful decoding or 0 for an observed failure. Leave `power_dbm` blank if unavailable. Omit a row when the outcome is unknown. |

Use one unique `burst` ID per transmission, including separate IDs for
retries. Reuse it across receivers and both observation tables. A packet
sequence number alone may repeat. The join uses `burst` and `receiver`.
Every record must agree on center frequency in hertz and VDES Link ID.
Link ID selects the physical transmission mode. Convert each timestamp
to the estimated UTC **transmission start** using clock and propagation
corrections as applicable. Supply ISO 8601 UTC times with seconds, up to
six fractional digits and a `Z` or `+00:00` suffix. Each observation must
be within `time_tolerance_ms` of the reference start, inclusive. The
example's 2 ms tolerance is an experiment choice. The tool rejects
duplicate keys, unknown opportunities, inconsistent modes and excessive
clock offsets. It does not infer a match from close timestamps.

## Read the denominators

The JSON contains the manifest, SHA-256 digests of the four input files
and one group per stratum, receiver, frequency and Link ID. Each
opportunity belongs to exactly one of `paired`, `model_only`,
`measurement_only` or `neither`. Only paired observations contribute
to PER and disagreement. A model false positive is a simulated success
with an observed field failure. A false negative is the opposite.

Power errors use **model minus measurement**, in dB. They include failed
decodes whenever both power values exist. Use the same averaging window,
bandwidth and antenna reference plane on both sides. The two example
power errors are +2 and −4 dB. Their mean is −1 dB, mean absolute error
is 3 dB and root mean square error is about 3.162 dB. The sheltered group
has no observations, so its rates and power statistics are JSON `null`.
Missing weak signals can bias the comparison even when the arithmetic
is correct. Report missing counts and examine the original receiver logs
before attributing any discrepancy to the propagation model.
