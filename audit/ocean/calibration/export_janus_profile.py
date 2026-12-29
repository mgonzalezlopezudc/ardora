#!/usr/bin/env python3
"""Export a sealed, holdout-qualified JANUS predictor for JanusPerRadio."""

import argparse
from pathlib import Path
import check_janus_field as gate


def export(directory, output, frozen_sha256, predictor_sha256, results_sha256):
    design, frozen, attempts, selections = gate.prepare(directory)
    gate.verify_evidence(directory, design["evidence"])
    saved_frozen, frozen_hash = gate.read(directory / "frozen.json")
    gate.require(frozen_hash == frozen_sha256 and saved_frozen == frozen, "frozen design/inventory/checker mismatch")
    predictor = gate.fit_predictor(directory, frozen, frozen_hash, attempts, selections["calibration"])
    saved_predictor, predictor_hash = gate.read(directory / "predictor.json")
    gate.require(predictor_hash == predictor_sha256 and saved_predictor == predictor, "predictor/calibration mismatch")
    results = gate.evaluate(directory, frozen, predictor, predictor_hash, attempts, selections["holdout"])
    saved_results, results_hash = gate.read(directory / "results.json")
    gate.require(results_hash == results_sha256 and saved_results == results, "results/holdout mismatch")
    gate.require(results["equivalent_on_observed_mix"], "holdout equivalence failed")
    for key in ("collection", "license", "population", "decoder_version"):
        gate.require("\n" not in design[key] and "\r" not in design[key], f"invalid metadata value: {key}")
    table = "snir_db,per\n" + "".join(f"{x:.17g},{y:.17g}\n" for x, y in zip(predictor["knot_db"], predictor["per"]))
    metadata = {
        "schema": "acoustic-per-v3", "profileId": gate.PROFILE["id"],
        "conditioning": "conditional-on-attempt", "snirUnits": "dB", "statistic": "mean",
        "centerFrequencyHz": "11520", "bandwidthHz": "4160", "payloadBits": "64", "frameBits": "64",
        "preambleDurationSeconds": "0.2", "headerDurationSeconds": "0", "dataDurationSeconds": "0.9",
        "modulation": "FH-BFSK", "encoding": "1/2 convolutional, K=9, interleaved",
        "channel": "observed-mix", "window": "whole", "sensitivityConvention": "minimum-frame-power-dBm",
        "sensitivityDbm": f'{design["sensitivity_dbm"]:.17g}', "outOfRange": "error",
        "tableSha256": gate.digest(table.encode()), "provenance": design["collection"], "kind": design["kind"],
        "population": design["population"], "license": design["license"], "toolVersion": design["decoder_version"],
        "seed": "0", "trials": str(results["holdout_compared"]), "uncertainty": "group-weighted-holdout-equivalence",
        "frozenSha256": frozen_hash, "predictorSha256": predictor_hash, "resultsSha256": results_hash,
        "exporterSha256": gate.digest(Path(__file__).read_bytes()),
    }
    # Create a new directory so pre-existing artifacts can never be overwritten.
    output.mkdir()
    (output / "janus-per.csv").write_text(table, encoding="utf-8")
    (output / "janus-per.profile").write_text("".join(f"{k}={v}\n" for k, v in metadata.items()), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--frozen-sha256", required=True)
    parser.add_argument("--predictor-sha256", required=True)
    parser.add_argument("--results-sha256", required=True)
    args = parser.parse_args()
    try:
        export(args.directory, args.output, args.frozen_sha256, args.predictor_sha256, args.results_sha256)
    except (OSError, ValueError, OverflowError) as error:
        parser.exit(2, f"export: {error}\n")


if __name__ == "__main__":
    main()
