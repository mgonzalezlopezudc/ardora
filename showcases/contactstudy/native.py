# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure the same observation through native acoustic, VDE and bundle paths."""
import argparse
import csv
import json
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tests/maritime"))
from research import environment, digest
from evidence import result_metadata

# Chosen bearer, submissions at the buoy's bundle layer and at the collector.
CASES = {"AcousticDirect": ("ter", 0, 0), "RelayTer": ("ter", 0, 0),
         "RelaySat": ("sat", 0, 0), "Collect": ("dtn", 1, 1),
         "Miss": ("dtn", 1, 0), "Plan": ("dtn", 1, 1), "PlanMiss": ("dtn", 0, 0),
         "Routine": ("dtn", 1, 1), "Urgent": ("ter", 0, 0)}
SECOND = 10**12


def check(ok, message):
    if not ok:
        raise ValueError(message)


def verify(directory, name):
    metadata = result_metadata(directory)
    check((metadata["config"], metadata["seed"], metadata["run"], metadata["horizon_s"]) ==
          (name, 0, 0, "123"), f"{name}: vector identity mismatch")
    text = (directory / f"{name}.sca").read_text()
    attrs = dict(re.findall(r"^attr (\w+) (.+)$", text, re.M))
    direct = name == "AcousticDirect"
    network = "ardora.showcases.maritimegatewayvde.unified.UnifiedObservation" if direct else "ContactStudy"
    check((attrs["configname"], attrs["network"], attrs["runnumber"], attrs["seedset"]) ==
          (name, network, "0", "0"), f"{name}: wrong run")
    check("Simulation time limit reached -- at t=123s," in (directory / "simulation.log").read_text(),
          f"{name}: wrong horizon")
    bearer, submissions, forwards = CASES[name]

    def count(path, expected):
        module, metric = path.split()
        observed = re.findall(r"^scalar \w+\." + re.escape(module) + " " + re.escape(metric) + r" (\S+)$", text, re.M)
        check(observed == [str(expected)], f"{name}: {path} expected {expected}, found {observed}")

    if not direct:
        count("relay.wlan[1].mac sentDownPk:count", 1)
        count("collector.agent accepted", submissions)
        count("collector.app[0] submitted", forwards)
        count("collector.agent storedBytes", 0)
        if name == "Miss":
            count("collector.agent expired", 1)
    count("gateway.agent accepted", int(bearer == "dtn"))
    count("gateway.app[1] submitted", submissions)
    count("shore.agent delivered", forwards)
    if name == "PlanMiss":
        count("gateway.agent expired", 1)

    def capture(suffix, expected):
        with (directory / f"{name}{suffix}.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        times = [int(r["time_ticks"]) for r in rows]
        check(times == sorted(times) and all(r["scale_exp"] == "-12" for r in rows)
              and rows[-1]["event"] == "finished" and times[-1] == 123 * SECOND, f"{name}: incomplete capture")
        received = [r for r in rows if r["event"] == "receipt"]
        check(len(received) == expected and [r["result"] for r in rows if r["event"] == "sinkTotal"] ==
              [str(expected)], f"{name}: wrong sink count")
        return [r for r in rows if r["event"] not in ("receipt", "sinkTotal")], received

    events, radio = capture("", int(bearer != "dtn"))
    other, bundles = capture("-dtn", forwards)
    check(events == other, f"{name}: inconsistent gateway history")
    def one(kind):
        row, = [r for r in events if r["event"] == kind]
        return row

    sent, admitted, handoff, completion = map(one, ("sent", "admission", "handoff", "completion"))
    receipts = radio + bundles
    expected_mask = 12 if name == "RelaySat" else 8 if name in ("Collect", "Plan", "Miss", "PlanMiss") else 14
    check(int(handoff["ready_mask"]) == expected_mask and sent["ready_mask"] == "1",
          f"{name}: mismatched service availability")
    check(sent["bearer"] == "acoustic" and handoff["bearer"] == completion["bearer"] == bearer
          and completion["result"] == "0" and completion["request_id"] == handoff["request_id"],
          f"{name}: service result")
    check(all((r["source_id"], r["sequence"]) == ("42", "0")
              for r in (sent, admitted, handoff, completion, *receipts))
          and all(r["wire_hex"] == sent["wire_hex"] for r in (admitted, handoff, *receipts))
          and len(bytes.fromhex(sent["wire_hex"])) == 33, f"{name}: observation changed")
    start, arrival, offer = (int(r["time_ticks"]) for r in (sent, admitted, handoff))
    # Each acoustic hop transmits for 176.8 ms. Both paths cover 300 m.
    check((start, arrival - start, offer) == (63 * SECOND, 376800000000 if direct else 553600000000, 64 * SECOND),
          f"{name}: unexpected acoustic timing")
    receipt = int(receipts[0]["time_ticks"]) if receipts else None
    if receipt is not None:
        check(offer < receipt < start + (8 if name == "Urgent" else 50) * SECOND, f"{name}: stale delivery")
        if forwards:
            check(98 * SECOND <= receipt < 102 * SECOND, f"{name}: outside vessel contact")
    return dict(bearer=bearer, ready_mask=expected_mask, acoustic_s=(arrival - start) / SECOND, queued_s=(offer - arrival) / SECOND,
                gateway_submissions=submissions, collector_forwards=forwards,
                receipt_s=receipt / SECOND if receipt else None,
                service_s=(receipt - offer) / SECOND if receipt else None), metadata


def run(out, mode):
    out.mkdir(parents=True, exist_ok=False)
    env = environment(mode)
    paths = [HERE, HERE.parent / "maritimegatewayvde" / "adaptive", HERE.parent / "maritimegatewayvde" / "unified"]
    sources = [Path(__file__), *(p for d in paths for p in d.iterdir() if p.suffix in (".ini", ".xml", ".ned")),
               HERE / "contacts.csv", HERE / "late.csv"]
    def inputs():
        return {str(p.relative_to(ROOT)): digest(p) for p in sources}
    env["inputs"] = inputs()
    (out / "environment.json").write_text(json.dumps(env, indent=2))
    results, runs = {}, []
    for name in CASES:
        work = out / name
        work.mkdir()
        command = ["ardora", "--" + mode, "-u", "Cmdenv", "-c", name, "-r", "0", f"--result-dir={work}"]
        with (work / "simulation.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
        results[name], metadata = verify(work, name)
        runs.append(dict(config=name, command=command, metadata=metadata))
        (out / "runs.json").write_text(json.dumps(runs, indent=2))
    check(inputs() == env["inputs"] and all(digest(Path(env[key])) == env[key + "_sha256"]
                                           for key in ("binary", "inet_binary")), "inputs changed during run")
    check(results["Collect"] == results["Plan"] == dict(results["Routine"], ready_mask=8), "collection controls disagree")
    check(results["RelayTer"] == results["Urgent"], "urgency control disagrees")
    (out / "controls.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    run(args.out.resolve(), args.mode)
