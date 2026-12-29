# ARDORA research dataset 1.0

From the extracted directory, run `python3 -S audit/reference/replay.py`.
This requires only Python's standard library. The replay verifies the
size and SHA-256 digest of all eleven inputs in [the manifest](dataset.json)
before recomputing the following comparisons.

* [Satellite overlap](../coexistence/overlap/README.md) reconstructs 288
  passes from radio events, repeats policy selection on the training seeds
  and checks the held-out results. The main comparison uses a 2 dB capture
  threshold. The separate default-threshold trace is integrity checked.
* [Acoustic availability](../ocean/deployment/README.md) fits forecasts
  to earlier directed-link counts and scores them on later observations.
  The counts summarize the Werbellin and Sesimbra campaigns from
  [ASUNA](https://sites.google.com/marsci.haifa.ac.il/asuna/). Consult
  the original providers for attribution and reuse terms. The package
  contains no raw modem logs and grants no additional rights to source data.
* [Observatory XIII](../ocean/xiii/README.md) derives warning times,
  freshness and resilience from six offered readings in each of 16 cases.
  The simulation record and energy fields are integrity checked. Recomputing
  radio energy requires a native simulation.

The replay uses the same analysis code as the experiments. It detects
changed inputs and discrepancies in the saved tables. Independent receiver
calibration and validation of the physical assumptions remain separate
tasks. The included ARDORA analysis code uses
[LGPL-3.0-or-later](https://www.gnu.org/licenses/lgpl-3.0.html).
The study notes also link to experiments in the full source distribution.

To rebuild the ZIP from that distribution, run
`python3 audit/reference/package.py /tmp/ardora-research-1.0.zip` with
a fresh output path. The dataset version identifies this collection of
results independently of the simulator release.
