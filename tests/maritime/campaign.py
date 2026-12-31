"""Expand maritime INI sweeps with OMNeT++ and run experiments with per-run results."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import json
from pathlib import Path
import re
import sys
import time
from evidence import input_hashes, result_metadata
from execution import execute, execute_isolated
from research import ROOT, select_entries, environment, digest

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs


def run_numbers(output):
    match = re.search(r"^Run numbers:[ \t]*([0-9 \t]+)$", output, re.M)
    count = re.search(r"^Number of runs: (\d+)$", output, re.M)
    numbers = list(map(int, match[1].split())) if match else []
    if not count or not numbers or len(set(numbers)) != len(numbers) or len(numbers) != int(count[1]):
        raise ValueError("Incomplete run enumeration\n" + output[-500:])
    return numbers


def can_batch(entry):
    # These sweeps write only to result-dir and use the repetition as seed.
    # Other scenarios may export to fixed paths in their working directory.
    return (entry["ini"] == "showcases/acousticmodems/omnetpp.ini"
            and entry["config"] in ("Quiet", "Transition", "Noisy"))


def simulate(group, horizon, timeout):
    first, base, directory = group[0]
    batch = len(group) > 1
    if batch:
        index = directory.name.split("-")[0]
        directory = directory.parent / f"batch-{index}"
        command = base + ["--result-dir=" + str(directory.parent / (index + "-${runnumber}")),
                          "--cmdenv-redirect-output=true", "--cmdenv-output-file=${resultdir}/simulation.log"]
    else:
        command = base + ["-r", str(first["run"]), "--result-dir=" + str(directory)]
    if horizon:
        command.append(f"--sim-time-limit={horizon}s")
    outcome = execute_isolated(command, ROOT / first["ini"], ROOT, directory, timeout)
    if batch:
        # Process times belong to the batch. Never attribute them to each seed.
        (directory / "execution.json").write_text(json.dumps(outcome, indent=2))
    rows = []
    for entry, _, target in group:
        row = ({**entry, "command": command, "status": outcome["status"],
                "batch": directory.name, "directory": target.name} if batch else {**entry, **outcome})
        if not outcome["status"]:
            try:
                meta = result_metadata(target)
                if batch and (meta["config"], meta["run"], meta["seed"]) != (entry["config"], entry["run"], entry["run"]):
                    raise ValueError(f"{target}: unexpected configuration, repetition or seed")
                row["metadata"] = meta
            except (OSError, ValueError) as error:
                # The wider catalogue allows recording to be disabled. Batched
                # runs must each establish completion and their own identity.
                if batch:
                    row.update(status=1, error=str(error))
                else:
                    row["metadata_error"] = str(error)
        rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pattern", default=".")
    add_jobs(parser)
    parser.add_argument("--timeout", type=int, help="Per-run timeout in seconds (implies --isolate-runs)")
    parser.add_argument("--isolate-runs", action="store_true", help="Start a fresh process for every repetition")
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--horizon", type=int, help="Override the configured duration in seconds")
    args = parser.parse_args()
    entries = select_entries(args.pattern)
    timeout = 300 if args.timeout is None else args.timeout
    if not entries or timeout <= 0 or (args.horizon is not None and args.horizon <= 0):
        parser.error("Select configurations and positive limits")
    output = args.output.resolve()
    output.mkdir(parents=True)
    start = time.monotonic()
    provenance = environment(args.mode)
    provenance["jobs"] = args.jobs
    provenance["inputs"] = input_hashes(ROOT, {str(Path(entry["ini"]).parent) for entry in entries})
    (output / "environment.json").write_text(json.dumps(provenance, indent=2))
    groups = []
    results = []
    def expand(index_entry):
        index, entry = index_entry
        ini = ROOT / entry["ini"]
        # OMNeT++ resolves unqualified network names against the NED
        # package of the original INI directory. Keep that identity while
        # running each process in its own writable working directory.
        base = [str(ROOT / "bin/ardora"), "--" + args.mode, "-u", "Cmdenv",
                "-f", str(ini), "-c", entry["config"]]
        query = execute(base + ["-q", "runnumbers"], ini.parent, output / f"query-{index}", timeout)
        try:
            if query["status"]:
                raise ValueError("OMNeT++ query failed")
            runs = run_numbers((output / query["directory"] / "simulation.log").read_text())
        except ValueError as error:
            return [], [{**entry, **query, "error": str(error)}]
        return [({**entry, "run": number}, base, output / f"{index}-{number}") for number in runs], []

    enumeration_start = time.monotonic()
    with ThreadPoolExecutor(min(args.jobs, len(entries))) as pool:
        for expanded, errors in pool.map(expand, enumerate(entries)):
            if expanded and not args.isolate_runs and args.timeout is None and can_batch(expanded[0][0]):
                groups.append(expanded)
            else:
                groups.extend([task] for task in expanded)
            results.extend(errors)
    plan = [row for group in groups for row, _, _ in group]
    (output / "plan.json").write_text(json.dumps(plan, indent=2))
    enumeration_s = time.monotonic() - enumeration_start

    if not args.list and groups:
        run_group = partial(simulate, horizon=args.horizon, timeout=timeout)
        with ThreadPoolExecutor(min(args.jobs, len(groups))) as pool:
            for rows in pool.map(run_group, groups):
                results.extend(rows)
                with (output / "runs.jsonl").open("a") as stream:
                    for result in rows:
                        stream.write(json.dumps(result) + "\n")
    (output / "results.json").write_text(json.dumps(results, indent=2))
    failures = sum(bool(row["status"] or "error" in row) for row in results)
    changed = any(digest(Path(provenance[key])) != provenance[key + "_sha256"]
                  for key in ("binary", "inet_binary"))
    inputs_changed = input_hashes(ROOT, {str(Path(entry["ini"]).parent) for entry in entries}) != provenance["inputs"]
    (output / "summary.json").write_text(json.dumps(dict(list_only=args.list, requested=len(entries),
        enumerated=len(plan), results=len(results), failures=failures, library_changed=changed, inputs_changed=inputs_changed,
        enumeration_s=enumeration_s, wall_s=time.monotonic() - start), indent=2))
    print(f"{len(plan)} runs enumerated, {failures} query or simulation failures")
    return int(bool(failures or changed or inputs_changed))


if __name__ == "__main__":
    raise SystemExit(main())
