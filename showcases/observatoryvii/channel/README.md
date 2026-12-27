# Propagation and calibration controls

This directory checks native propagation components and existing solver inputs;
it does not alter the reduced annual model in [Observatory VI](../../observatoryvi/ENVIRONMENT.md).
The [evidence report](../../../audit/ocean/vii/channel/README.md) distinguishes
solver outputs, analytical perturbations and native simulation checks.

From the repository root:

```sh
python3 showcases/observatoryvii/channel/solver_checks.py
python3 showcases/observatoryvii/channel/synthetic_controls.py
python3 showcases/observatoryvii/channel/test_calibrate.py
source ./setenv
MODE=release tests/run-test tests/unit/AcousticDoppler_1.test \
  tests/unit/AcousticPathLoss_1.test tests/unit/AcousticSspPropagation_1.test \
  tests/unit/AcousticBackgroundNoise_1.test tests/unit/OpticalPathLoss_1.test \
  tests/module/ImportedAcousticOverlap_1.test
```

`solver_checks.py` verifies the hashes of 30 committed BELLHOP input/output
pairs and their converted link table, recomputes incoherent power sum,
first-arrival delay and weighted RMS delay spread, and compares each to the
stored table. Its motion and frequency samples are synthetic solver jobs, not
measurements. It does not rerun BELLHOP. `synthetic_controls.py` isolates
extinction and a pickup-coil angle projection, with no simulator or solver
claim. The native induction path-loss model assumes coaxial loops; the simple
projection is not an implemented orientation-aware propagation model.

## Screening an acquisition

`calibrate.py MANIFEST INVENTORY OUTCOMES` ingests JSON files and applies the
fixed IV statistical gate. It prints results only after inventory checks pass.
The manifest is an object containing nonempty strings `collection`, `source`,
`rights`, `acquisition_groups`, `decoder`, `eligibility_method`,
`statistic_method`, `profile`, plus SHA-256 hex strings `inventory_sha256` and
`outcomes_sha256`. The supported profile is `64-bit-mean-snir`; a collection
ID selects the group split deterministically. These metadata are declarations,
not verified evidence of rights, correct decoding or group independence.

The inventory is a JSON array of records with `group`, `receiver`, `offer`,
`profile`, boolean `eligible`, `snir_db` and `split`. The unique key is the
first three fields. Use `gate.group_split(groups)` from `calibrate.py` to assign
`calibration` and `holdout` after setting `gate.COLLECTION` to the declared
collection ID. Do this before inspecting outcomes and freeze that inventory and
its hash. Eligible records require a finite whole-frame statistic in the IV
bins. The outcomes array has the same keys and `detected` and `success`
booleans for every eligible record; undetected is failure. Ineligible records
must still have matching entries; their outcome fields are ignored. The tool rejects
missing keys, hashes, mismatched profiles, leaking splits, missing outcomes and
insufficient independent group support; the IV implementation defines exact
rules. Separate acquisition groups must be established independently; merely
assigning different names cannot make correlated frames independent.

`test_calibrate.py` creates synthetic files and verifies a passing case plus
missing provenance, changed outcome bytes, leaking groups and insufficient
support. The test data and its intervals do not qualify a field model. No real
measurement files were supplied or fitted, and a passing statistical screen is
not a full empirical qualification. Freeze the complete design and predictor
before opening holdout outcomes, verify source rights and hashes, decoder,
eligibility and group independence, then follow all requirements in
[Observatory IV's gate](../../observatoryiv/CALIBRATION.md).
