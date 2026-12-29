# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the Observatory IX calendars on an OMNeT++ packet network."""
import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT / "showcases"), str(ROOT / "tests/maritime")]
from observatoryix import run as ix
from observatoryviii import decisions
from research import environment, digest

NETWORK = "ardora.showcases.observatoryx.WarningSector"
TIMING = ("prompt", "variable")
CONTROLS = tuple((case, "prompt") for case in ix.CONTROLS) + (
    (ix.CONTROLS[1], "boundary"), (ix.CONTROLS[1], "expired"))
SOURCES = [HERE / "WarningSector.cc", HERE / "WarningSector.ned", Path(__file__).resolve(),
           Path(ix.__file__), Path(decisions.__file__)]


@dataclass(frozen=True)
class Trial:
    seed: int
    case: ix.Case
    timing: str

    def hold(self, frame):
        if self.timing == "variable":
            draw = ix.draw(self.seed, frame, "backhaul")[0]
            return 45 if draw < 32 else 25 if draw < 64 else 0
        return {"prompt": 0, "boundary": 35, "expired": 36}[self.timing]

    def workload(self, flags):
        # Schedule simultaneous transmissions in IX's indexed priority order.
        def order(record):
            frame, site = record
            return frame, ix.draw(self.seed, frame, "priority", site)

        for frame, site in sorted(flags, key=order):
            scope = None if self.case.link == "shared" else site
            corrupt = self.case.link == "closed" or (
                self.case.link != "open" and ix.draw(self.seed, frame, "loss", scope)[0] < 64)
            yield f"{frame} {site} {int(corrupt)} {self.hold(frame)}\n"


def configure(out, trials):
    for number, trial in enumerate(trials):
        run = out / str(number)
        run.mkdir()
        _, flags = ix.generate(trial.seed, trial.case)
        (run / "input.txt").write_text("".join(trial.workload(flags)))
    # Give each scenario its own measurement label. Using a short indexed
    # list also avoids expanding 1,287 parallel parameter values for every run.
    seeds = ",".join(str(seed) for seed in dict.fromkeys(t.seed for t in trials))
    settings = list(dict.fromkeys((t.case, t.timing) for t in trials))
    capacities = ",".join(str(case.capacity) for case, _ in settings)
    allowances = ",".join(str(case.radio_uj) for case, _ in settings)
    constraint = f"($seed == 899) == ($setting < {len(CONTROLS)})" if len(trials) > len(settings) else "true"
    (out / "study.ini").write_text(f"""[Config PacketStudy]
network = {NETWORK}
sim-time-limit = 2592000s
warmup-period = 0s
**.scalar-recording = true
**.vector-recording = false
seed-set = ${{seed={seeds}}}
measurement-label = ${{setting=0..{len(settings) - 1}}}
iteration-nesting-order = seed,setting,*
constraint = {constraint}
result-dir = ${{runnumber}}
output-scalar-file = ${{resultdir}}/run.sca
*.sector.workload = "${{resultdir}}/input.txt"
*.shore.trace = "${{resultdir}}/shore.txt"
*.capacity = ${{slots={capacities} ! setting}}
*.allowanceUJ = ${{budget={allowances} ! setting}}
""")


def validate_runs(log, count):
    run_ids = re.findall(r"^Assigned runID=(.+)$", log, re.M)
    terminations = re.findall(r"Simulation time limit reached -- at t=([0-9.]+s),", log)
    finishes = re.findall(r"Calling finish\(\) at end of Run #(\d+)", log)
    if (len(set(run_ids)) != count or len(run_ids) != count or terminations != ["2592000s"] * count
            or list(map(int, finishes)) != list(range(count))):
        raise ValueError("Missing or incomplete simulation")
    return run_ids


def read_scalars(run, trial, run_id):
    lines = (run / "run.sca").read_text().splitlines()
    required = {f"run {run_id}", "attr configname PacketStudy", f"attr network {NETWORK}",
                f"attr runnumber {run.name}", "attr repetition 0", f"attr seedset {trial.seed}",
                "config sim-time-limit 2592000s", "config warmup-period 0s",
                "config **.scalar-recording true", "config **.vector-recording false",
                f"par WarningSector allowanceUJ {trial.case.radio_uj}",
                f"par WarningSector capacity {trial.case.capacity}"}
    if not required.issubset(lines):
        raise ValueError(f"{run}: wrong simulation identity or configuration")
    ledger = {}
    for line in lines:
        if line.startswith("scalar "):
            _, module, key, value = line.split()
            if key in ledger:
                raise ValueError(f"{run}: duplicate {key}")
            ledger[key] = int(value)
    return ledger


def read_trace(path):
    receipts = []
    events = []
    for line in path.read_text().splitlines():
        kind, minute, value, *fields = line.split()
        if kind == "received":
            frame, = fields
            receipt = (int(minute), int(value), int(frame), 1)
            receipts.append(receipt)
            events.append((kind, receipt))
        else:
            witnesses = list(zip(map(int, fields[::2]), map(int, fields[1::2]), strict=True))
            events.append((kind, (int(minute), value, witnesses, 1)))
    warnings = {}
    by_trigger = {}
    for rule in decisions.RULES:
        warnings[rule] = list(decisions.decide(receipts, rule))
        for warning in warnings[rule]:
            minute, _, witnesses, route = warning
            # The decoder lists the receipt that triggered the warning first.
            trigger = (minute, *witnesses[0], route)
            by_trigger.setdefault(trigger, []).append((rule, warning))
    expected = []
    for receipt in receipts:
        expected.append(("received", receipt))
        expected.extend(by_trigger.get(receipt, ()))
    if events != expected:
        raise ValueError(f"{path}: warning order or witness mismatch")
    return tuple(receipts), warnings


def measure(run, trial, run_id):
    patches, flags = ix.generate(trial.seed, trial.case)
    if (run / "input.txt").read_text() != "".join(trial.workload(flags)):
        raise ValueError(f"{run}: changed workload")
    ledger = read_scalars(run, trial, run_id)
    receipts, warnings = read_trace(run / "shore.txt")
    # Validate the native packet path before scoring. IX has no delay variation.
    prompt, expected = ix.transmit(trial.seed, trial.case, flags)
    sensing = expected.pop("sensing_uJ")
    shifted = [(minute + trial.hold(frame), site, frame, route)
               for minute, site, frame, route in prompt]
    if ledger != expected or receipts != tuple(sorted(shifted, key=lambda x: x[0])):
        raise ValueError(f"{run}: packet identity, timing or ledger mismatch")
    row = dict(seed=trial.seed, case=trial.case.name, events=len(patches), calendar=ix.digest(patches),
               flags=ix.digest(flags), receipts=ix.digest(receipts), **{key: ledger[key] for key in expected},
               sensing_uJ=sensing)
    delays = {}
    for rule in decisions.RULES:
        score, hits = ix.score(patches, warnings[rule])
        row.update({f"{rule}_{key}": value for key, value in score.items()})
        row[f"{rule}_delays"] = " ".join(str(hits.get(day, "-")) for day in patches)
        delays[rule] = hits
    if trial.timing == "variable":
        ages = [minute - 20 * frame for minute, _, frame, _ in receipts]
        latest = {}
        overtaken = 0
        for _, site, frame, _ in receipts:
            if frame < latest.get(site, -1):
                overtaken += 1
            else:
                latest[site] = frame
        row.update(age30=ages.count(30), age50=ages.count(50), overtaken=overtaken)
    return row, delays


def reduce(out, trials, full):
    run_ids = validate_runs((out / "simulation.log").read_text(), len(trials))
    controls = list(ix.controls())
    results = {timing: ([], {}) for timing in TIMING}
    runs, checks = [], []
    for number, (trial, run_id) in enumerate(zip(trials, run_ids, strict=True)):
        run = out / str(number)
        row, delays = measure(run, trial, run_id)
        if number < len(CONTROLS):
            if number < len(controls):
                if row != controls[number]:
                    raise ValueError(f"Failed {trial.case.name} control")
            else:
                target = 40 if trial.timing == "boundary" else None
                if any(row[f"{r}_p95_min"] != target or row[f"{r}_hits"] != (30 if target else 0)
                       or row[f"{r}_unmatched"] != 0 for r in decisions.RULES):
                    raise ValueError(f"Failed {trial.timing} control")
            checks.append(dict(timing=trial.timing, **row))
        else:
            rows, lags = results[trial.timing]
            rows.append(row)
            lags[trial.seed, trial.case.name] = delays
        runs.append(dict(id=run_id, seed=trial.seed, case=trial.case.name, timing=trial.timing,
                         run=number, files={path.name: digest(path) for path in sorted(run.iterdir())}))
    save(out / "runs.json", runs)
    report = out / "report"
    report.mkdir()
    ix.write_csv(report / "controls.csv", checks)
    summary = {}
    for timing, (rows, lags) in results.items():
        path = report / f"{timing}.csv"
        ix.write_csv(path, rows)
        if timing == "prompt":
            phase = "holdout" if full else "development"
            reference = ROOT / f"audit/ocean/ix/{phase}/pairs.csv"
            if path.read_bytes() != reference.read_bytes():
                raise ValueError(f"Prompt panel differs from {reference}")
        if full:
            summary[timing] = ix.summarize(rows, lags)
    if full:
        save(report / "summary.json", summary)
    save(report / "manifest.json", dict(
        simulations=len(trials), controls=len(CONTROLS), python=sys.version.split()[0],
        sources={str(path.relative_to(ROOT)): digest(path) for path in SOURCES},
        results={path.name: digest(path) for path in sorted(report.iterdir())}))


def save(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n")


def campaign(out, full):
    out.mkdir(parents=True)
    seeds = ix.SEEDS if full else (899,)
    trials = [Trial(899, case, timing) for case, timing in CONTROLS]
    trials.extend(Trial(seed, case, timing) for seed in seeds for case in ix.PANEL for timing in TIMING)
    configure(out, trials)
    omnet = Path(shutil.which("opp_run")).resolve().parents[1]
    build = ["g++", "-std=c++17", "-fPIC", "-shared", "-O2", f"-I{omnet}/include",
             str(HERE / "WarningSector.cc"), "-o", "libWarningSector.so"]
    command = [str(ROOT / "bin/ardora"), "--release", "-l", str(out / "WarningSector"),
               "-u", "Cmdenv", "-f", "study.ini", "-c", "PacketStudy"]
    subprocess.run(build, cwd=out, check=True)
    env = environment("release")
    env.update(omnetpp=(omnet / "Version").read_text().strip(), build=build, command=command,
               probe_sha256=digest(out / "libWarningSector.so"))
    save(out / "environment.json", env)
    with (out / "simulation.log").open("w") as log:
        subprocess.run(command, cwd=out, stdout=log, stderr=subprocess.STDOUT, check=True)
    if digest(Path(env["binary"])) != env["binary_sha256"] or (
            digest(Path(env["inet_binary"])) != env["inet_binary_sha256"]):
        raise ValueError("Simulator libraries changed")
    reduce(out, trials, full)
    print(f"Verified {len(trials)} packet simulations. Results in {out / 'report'}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--full", action="store_true", help="rerun all forty IX calendars")
    args = parser.parse_args()
    campaign(args.out.resolve(), args.full)
