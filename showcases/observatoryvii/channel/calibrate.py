#!/usr/bin/env python3
"""Screen a predeclared acquisition inventory with the Observatory IV gate.

Input JSON is already decoded and joined by stable identifiers; this tool does
not validate field provenance, decoder, group independence, or eligibility.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

IV = Path(__file__).resolve().parents[2] / "observatoryiv" / "calibration.py"
spec = importlib.util.spec_from_file_location("iv_calibration", IV)
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def evaluate(manifest_path, inventory_path, outcomes_path):
    manifest = json.loads(manifest_path.read_text())
    required = ("collection", "source", "rights", "acquisition_groups", "decoder",
                "eligibility_method", "statistic_method", "profile")
    if any(not isinstance(manifest.get(k), str) or not manifest[k].strip() for k in required):
        raise ValueError("missing provenance or profile declaration")
    if manifest["profile"] != "64-bit-mean-snir":
        raise ValueError("unsupported profile; expected 64-bit mean SNIR")
    gate.COLLECTION = manifest["collection"]  # Collection ID fixes the group split.
    if digest(inventory_path) != manifest.get("inventory_sha256"):
        raise ValueError("inventory hash mismatch")
    rows = json.loads(inventory_path.read_text())
    if any(row.get("profile") != manifest["profile"] for row in rows):
        raise ValueError("inventory profile mismatch")
    # The IV implementation labels this fixed mathematical profile synthetic.
    rows = [dict(row, profile="synthetic-64-bit-mean-snir") for row in rows]
    gate.inventory(rows)  # Validate split and support before reading outcome data.
    if digest(outcomes_path) != manifest.get("outcomes_sha256"):
        raise ValueError("outcome hash mismatch")
    outcomes = json.loads(outcomes_path.read_text())
    result = gate.run(rows, outcomes)
    result["interval_within_tolerance"] = result.pop("equivalent_on_synthetic_mix")
    return {"scope": "screening only; provenance and independence are declarations",
            "manifest_sha256": digest(manifest_path), "inventory_sha256": digest(inventory_path),
            "outcomes_sha256": digest(outcomes_path), "result": result}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("outcomes", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.manifest, args.inventory, args.outcomes), indent=2))


if __name__ == "__main__":
    main()
