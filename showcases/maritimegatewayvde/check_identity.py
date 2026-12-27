#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify survey receipts on the simulated return path and the unchanged legacy control."""
import argparse
import csv
import json
from pathlib import Path
import re
import struct
import subprocess

HERE = Path(__file__).resolve().parent / "unified"
CASES = ("SurveyEpoch", "SurveyRetry", "SurveyConflict", "SurveyBatchEpoch", "SurveyBatchRetry",
         "SurveyBatchConflict", "SurveyAtomic", "SurveyMalformed", "ReturnUdp")


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def expected(name, attempt):
    # Build the record independently of the C++ encoder, including signed milliC.
    second = attempt == 2
    epoch = 8 if second and name.endswith("Epoch") else 7
    first = 5 if second and name == "SurveyAtomic" else 3
    items = [(first, 62000000000, 13000)]
    if "Batch" in name or name == "SurveyAtomic":
        items.append((4, 62500000000, 13500))
    if second and name.endswith(("Conflict", "Atomic")):
        seq, stamp, temp = items[-1]
        items[-1] = (seq, stamp, temp + 1)
    if name == "SurveyMalformed":
        items = [(4, 62000000000, 13000), (5, 72000000000, 13501)] if second else [
            (3, 62000000000, 13000), (3, 62500000000, 13500)]
    payload = struct.pack(">IBB", attempt, 2, len(items))
    for seq, stamp, temp in items:
        payload += struct.pack(">BBBBIIIQiII", 2, 1, 1, 1, 512, epoch, seq, stamp, temp, 1, 1)
    return struct.pack(">BIIIQH", 1, 512, epoch, items[0][0], 62000000000, len(payload)) + payload


def check(folder, name, log):
    text = (folder/f"{name}.sca").read_text()
    require(f"attr configname {name}\n" in text and "attr runnumber 0\n" in text, name)
    require("Simulation time limit reached -- at t=123s" in log and "undisposed object" not in log, name)
    values = {f"{node}.{metric}": int(value) for node, metric, value in re.findall(
        r"^scalar UnifiedObservation\.(gateway|shore)\.app\[[03]\] (\w+) (\d+)$", text, re.M)}
    with (folder/f"{name}.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    require(rows[-1]["event"] == "finished", name)
    if name == "ReturnUdp":
        require(values["gateway.timelyReceipts"] == values["shore.unique"] == 1, name)
        require(values["gateway.ignoredReceipts"] == 0, name)
        return {"timely": 1}
    records = {event: [r for r in rows if r["event"] == event] for event in ("sent", "admission", "handoff", "receipt")}
    bad = name == "SurveyMalformed"
    epoch = name.endswith("Epoch")
    retry = name.endswith("Retry")
    conflict = name.endswith(("Conflict", "Atomic"))
    for event, packets in records.items():
        numbers = [2] if bad and event != "sent" else [1, 2]
        require([r["wire_hex"] for r in packets] == [expected(name, n).hex() for n in numbers], (name, event))
    handoff = records["handoff"]
    require([r["bearer"] for r in handoff] == (["udp", "ter"] if retry else ["udp"]*len(handoff)), name)
    require(all(r["bearer"] == "optical" for r in records["sent"]), name)
    receipts = [row.split()[2:] for row in log.splitlines() if row.startswith("SURVEY receipt ")]
    if epoch:
        verdicts = [(1, 1), (1, 0), (2, 1), (2, 0)]
    elif retry:
        verdicts = [(1, 0), (2, 1)]
    else:
        verdicts = [(1, 1)] if conflict else []
    require([(int(r[3]), int(r[4])) for r in receipts] == verdicts, (name, receipts))
    for time, source, sequence, attempt, match in receipts:
        sent = handoff[int(attempt)-1]
        require((source, sequence) == (sent["source_id"], sent["sequence"]), name)
        if epoch or retry:
            require(float(time) > int(handoff[1]["time_ticks"])*1e-12, name)
    count = 2 if "Batch" in name or name == "SurveyAtomic" else 1
    unique = 0 if bad else count*(1+epoch)
    checks = {"gateway.timelyReceipts": sum(m for n, m in verdicts),
              "gateway.ignoredReceipts": sum(1-m for n, m in verdicts),
              "gateway.supersededAttempts": int(retry), "gateway.confirmationTimeouts": int(conflict or bad),
              "gateway.queued": 0, "gateway.malformed": int(bad), "shore.unique": unique,
              "shore.uniquePayloadBytes": 36*unique, "shore.duplicates": count*retry,
              "shore.conflicts": int(conflict), "shore.malformed": int(bad),
              "shore.receiptsSent": len(verdicts)}
    for key, value in checks.items():
        require(values.get(key) == value, (name, key, values.get(key), value))
    return {"counts": checks, "receipts": receipts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True)
    results = {}
    for case in CASES:
        folder = output/case
        folder.mkdir()
        with (folder/"run.log").open("w") as stream:
            subprocess.run(["ardora", "--"+args.mode, "-u", "Cmdenv", "-f", "identity.ini", "-c", case, "-r", "0",
                            f"--result-dir={folder}"], stdout=stream, stderr=subprocess.STDOUT, cwd=HERE, check=True)
        log = (folder/"run.log").read_text()
        results[case] = check(folder, case, log)
        if case in ("SurveyRetry", "SurveyBatchRetry"):
            changed = re.sub(r"^(SURVEY receipt .+ 1 )0$", r"\g<1>1", log, count=1, flags=re.M)
            try:
                check(folder, case, changed)
            except ValueError:
                continue
            raise RuntimeError("Missed altered stale acknowledgment")
    (output/"results.json").write_text(json.dumps(results, sort_keys=True, indent=2)+"\n")
    print(f"{len(results)} gateway receipt cases passed in {args.mode}")


if __name__ == "__main__":
    main()
