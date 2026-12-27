#!/usr/bin/env python3
"""Independently recompute moments of committed BELLHOP arrival files."""
import csv
import hashlib
import json
import math
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BASE = ROOT / "tests/module/data/acoustic-generated/moving"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def moments(path):
    lines = path.read_text().splitlines()
    count = int(lines[6])
    paths = [line.split() for line in lines[7:]]
    if len(paths) != count or not count or any(len(p) != 8 for p in paths):
        raise ValueError(f"invalid arrival count: {path}")
    rays = [(float(p[0])**2, float(p[2]), int(p[6]), int(p[7])) for p in paths]
    power = sum(p for p, _, _, _ in rays)
    mean = sum(p*t for p, t, _, _ in rays)/power
    return {"paths": count, "gain": power, "first_s": min(t for _, t, _, _ in rays),
            "spread_s": math.sqrt(sum(p*(t-mean)**2 for p, t, _, _ in rays)/power),
            "surface_paths": sum(surface > 0 for _, _, surface, _ in rays),
            "bottom_paths": sum(bottom > 0 for _, _, _, bottom in rays)}


def main():
    meta = json.loads((BASE / "playback/bellhop-provenance.json").read_text())
    links = BASE / "playback/links.csv"
    if not (sha(links) == meta["links.csvSha256"]):
        raise ValueError('sha(links) == meta["links.csvSha256"]')
    with links.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    if not (len(rows) == len(meta["files"]) == 30):
        raise ValueError('len(rows) == len(meta["files"]) == 30')
    summaries = []
    for index, (row, item) in enumerate(zip(rows, meta["files"])):
        arr, env = BASE / item["playback"], BASE / f"jobs/{index:06}/link.env"
        if not (sha(arr) == item["sha256"] and sha(env) == item["environmentSha256"]):
            raise ValueError('sha(arr) == item["sha256"] and sha(env) == item["environmentSha256"]')
        result = moments(arr)
        for field, column, tol in (("gain", "power_gain", 1e-14), ("first_s", "delay_s", 1e-9),
                                   ("spread_s", "delay_spread_s", 1e-9)):
            if not (abs(result[field] - float(row[column])) < tol):
                raise ValueError((index, field, result, row))
        summaries.append(result)
    if not (all(r["surface_paths"] and not r["bottom_paths"] for r in summaries)):
        raise ValueError('all(r["surface_paths"] and not r["bottom_paths"] for r in summaries)')
    if not (summaries[0]["first_s"] < summaries[12]["first_s"]):
        raise ValueError('summaries[0]["first_s"] < summaries[12]["first_s"]')
    # Frequency rows are separate solver jobs but lossless geometry has no absorption.
    if not (summaries[0] == summaries[1] == summaries[2]):
        raise ValueError('summaries[0] == summaries[1] == summaries[2]')
    # A missing arrival must not silently change the moments.
    original = (BASE / meta["files"][0]["playback"]).read_text().splitlines()
    with tempfile.TemporaryDirectory() as temp:
        bad = Path(temp) / "truncated.arr"
        bad.write_text("\n".join(original[:-1]) + "\n")
        try:
            moments(bad)
        except ValueError:
            pass
        else:
            raise AssertionError("truncated arrival file accepted")
    print(json.dumps({"solver_sha256": meta["solverSha256"], "jobs": len(rows),
                      "first": summaries[0], "last_outbound": summaries[12],
                      "note": "lossless synthetic solver inputs; no Doppler or field calibration"}, indent=2))


if __name__ == "__main__":
    main()
