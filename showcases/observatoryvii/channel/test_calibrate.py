#!/usr/bin/env python3
"""Exercise file ingestion, hash checks and negative controls with IV synthetic data."""
import copy
import json
import tempfile
from pathlib import Path
from calibrate import digest, evaluate, gate


def save(path, obj):
    path.write_text(json.dumps(obj, sort_keys=True))


with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp)
    m, i, o = (folder / name for name in ("manifest.json", "inventory.json", "outcomes.json"))
    rows, outcomes = gate.fixture()
    rows = [dict(row, profile="64-bit-mean-snir") for row in rows]
    save(i, rows)
    save(o, outcomes)
    manifest = {k: "synthetic fixture only" for k in ("source", "rights", "acquisition_groups", "decoder", "eligibility_method", "statistic_method")}
    manifest.update(collection=gate.COLLECTION, profile="64-bit-mean-snir", inventory_sha256=digest(i), outcomes_sha256=digest(o))
    save(m, manifest)
    result = evaluate(m, i, o)["result"]
    assert result["interval_within_tolerance"]
    assert result["groups"] == {"calibration": 1260, "holdout": 840}
    # The same bytes must remain traceable and split by acquisition group.
    def reject(label):
        try:
            evaluate(m, i, o)
        except ValueError:
            return
        raise AssertionError(f"accepted invalid {label}")
    altered = copy.deepcopy(manifest)
    altered["source"] = ""
    save(m, altered)
    reject("provenance")
    save(m, manifest)
    save(o, outcomes[:-1])
    reject("outcome hash")
    save(o, outcomes)
    altered_rows = copy.deepcopy(rows)
    altered_rows[0]["split"] = "holdout" if rows[0]["split"] == "calibration" else "calibration"
    save(i, altered_rows)
    altered = manifest | {"inventory_sha256": digest(i)}
    save(m, altered)
    reject("group leakage")
    save(i, rows[:120])
    save(m, manifest | {"inventory_sha256": digest(i)})
    reject("insufficient groups")
    print("Synthetic file ingestion passed; provenance, hash, group leakage and support controls rejected")
