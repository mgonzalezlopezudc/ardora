"""Measure checked commands and compare successful CI runs on matching workloads."""
from collections import Counter, defaultdict
import hashlib
import json
from math import ceil
import os
from pathlib import Path
import resource
from statistics import median
import subprocess
import sys
import time


def measure(path, command):
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = time.perf_counter()
    subprocess.run(command, check=True)
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    sample = dict(elapsed_seconds=time.perf_counter() - start,
                  cpu_seconds=usage.ru_utime + usage.ru_stime - before.ru_utime - before.ru_stime,
                  peak_rss_kib=usage.ru_maxrss)
    if path.stem in ("build", "validation", "native"):
        entries = subprocess.check_output(["git", "ls-files", "-s", "-z"]).split(b"\0")[:-1]
        sample["inputs"] = fingerprint(path.stem, entries, command,
                                       os.getenv("OMNETPP_NED_PACKAGE_EXCLUSIONS", ""))
    path.write_text(json.dumps(sample))


def fingerprint(phase, entries, command, exclusions):
    """Compare code changes on the same simulation inputs, ignoring reports."""
    def relevant(name):
        if phase == "build":
            return name in ("Makefile", "setenv", "src/makefrag") or (
                name.startswith("src/") and name.endswith((".cc", ".cpp", ".h", ".msg", ".icc")))
        if name in ("Makefile", "setenv", "bin/ardora", ".nedfolders", "tests/ardora_jobs.py"):
            return True
        if name.startswith(("examples/", "showcases/", "tutorials/", "src/")):
            return name.endswith((".ned", ".ini", ".xml", ".csv", ".txt", ".trace"))
        if name.startswith("tests/validation/"):
            return name.endswith(".ned") or (phase == "validation" and not name.startswith("tests/validation/test_"))
        if phase == "validation":
            return False
        return name in ("tests/run-test", "tests/parallel-fixtures.py", "tests/maritime/maritime.py") or (
            name.startswith(("tests/unit/", "tests/module/", "tests/protocol/")) and not name.endswith(".md"))

    digest = hashlib.sha256(json.dumps([phase, command, exclusions]).encode())
    for entry in entries:
        if relevant(os.fsdecode(entry.split(b"\t", 1)[1])):
            digest.update(b"\0" + entry)
    return digest.hexdigest()


def same_phase(current, previous, phase):
    return current[phase]["inputs"] == previous[phase]["inputs"]


def fixture_family(path):
    return path.removeprefix("tests/").removeprefix("protocol/").split("/")[0]


def probe_groups(lines):
    """Each worker writes one build marker after its own ccache records."""
    groups = {}
    counts = Counter()
    for line in lines:
        if not line.startswith("# build\t"):
            counts[line] += 1
            continue
        _, path, start, end = line.split("\t")
        family = fixture_family(path)
        group = groups.setdefault(family, dict(builds=0, seconds=0, hits=0, misses=0))
        group["builds"] += 1
        group["seconds"] += float(end) - float(start)
        group["hits"] += counts["direct_cache_hit"] + counts["preprocessed_cache_hit"]
        group["misses"] += counts["cache_miss"]
        counts.clear()
    return groups


def percentiles(seconds):
    ordered = sorted(seconds)
    # Nearest rank, including the maximum for fewer than ten observations.
    return dict(count=len(ordered), median=median(ordered), p90=ordered[ceil(0.9 * len(ordered)) - 1])


def fixture_groups(rows):
    groups = defaultdict(list)
    for row in rows:
        groups[fixture_family(row["fixture"])].append(row["elapsed_s"])
    return {family: dict(seconds=sum(times), **percentiles(times)) for family, times in groups.items()}


def simulation(folder, *others, expected=None):
    """Validation runs once. Collect all native work across the build's runners."""
    result = {name: json.loads((folder / f"{name}.json").read_text()) for name in ("build", "validation")}
    setup = folder / "setup.json"
    if setup.exists():
        result["setup"] = json.loads(setup.read_text())
    folders = (folder, *others)
    samples = [json.loads((f / "native.json").read_text()) for f in folders]
    if others:
        # Keep the slower batch duration independent of queue and setup delays.
        result["native"] = dict(elapsed_seconds=max(s["elapsed_seconds"] for s in samples),
                                cpu_seconds=sum(s["cpu_seconds"] for s in samples),
                                peak_rss_kib=max(s["peak_rss_kib"] for s in samples),
                                inputs="/".join(s["inputs"] for s in samples),
                                shard_seconds=[s["elapsed_seconds"] for s in samples])
    else:
        result["native"] = samples[0]
    stats = Counter()
    lines = []
    rows = []
    for path in folders:
        for line in (path / "ccache.txt").read_text().splitlines():
            key, value = line.split()
            if key in ("direct_cache_hit", "preprocessed_cache_hit", "cache_miss", "remote_storage_hit"):
                stats[key] += int(value)
        log = path / "native-compiler.log"
        if log.exists():
            lines.extend(log.read_text().splitlines())
        durations = path / "durations.jsonl"
        if expected is not None or durations.exists():
            rows.extend(map(json.loads, durations.read_text().splitlines()))
    hits = stats["direct_cache_hit"] + stats["preprocessed_cache_hit"]
    result["compiler"] = dict(hits=hits, calls=hits + stats["cache_miss"])
    # ccache already includes file-backed storage hits in the totals above.
    if "remote_storage_hit" in stats:
        result["compiler"]["incremental_hits"] = stats["remote_storage_hit"]
    # ccache logs one result per line. A direct miss may still hit after preprocessing.
    if lines:
        result["native"]["probe_groups"] = probe_groups(lines)
        counts = Counter(lines)
        hits = counts["direct_cache_hit"] + counts["preprocessed_cache_hit"]
        result["native"]["compiler"] = dict(hits=hits, calls=hits + counts["cache_miss"])
    if expected is not None:
        if sorted(row["fixture"] for row in rows) != sorted(expected) or any(row["exit"] != 0 for row in rows):
            raise ValueError(f"{folder.name}: missing, duplicate, unexpected or failed fixture")
    if rows:
        result["native"]["fixture_groups"] = fixture_groups(rows)
    for key in ("framework", "workload", "cpu"):
        result[key] = " / ".join((f / f"{key}.txt").read_text().strip() for f in folders)
    return result


def delta(current, previous):
    if not previous:
        return "—"
    return f"{100 * (current / previous - 1):+.1f}%"


def previous_commits(current, prior):
    """Keep the latest sample of each earlier commit, newest first."""
    if not prior:
        return []
    seen = {current["commit"]}
    history = []
    for record in [prior, *prior.get("history", [])]:
        if record["commit"] not in seen:
            seen.add(record["commit"])
            history.append({key: value for key, value in record.items() if key != "history"})
            if len(history) == 12:
                break
    return history


def sustained_changes(current, history):
    def compare(label, sample, previous):
        if len(previous) < 4:
            return
        baseline = median(item["elapsed_seconds"] for item in previous[1:])
        if baseline > 0 and min(sample["elapsed_seconds"], previous[0]["elapsed_seconds"]) >= 1.2 * baseline:
            print(f"\n**Sustained slowdown in {label}** on the last two matching commits "
                  f"({previous[0]['elapsed_seconds']:.3f} s and {sample['elapsed_seconds']:.3f} s). "
                  f"The preceding {len(previous) - 1} had a median of {baseline:.3f} s.")

    for name, sample in current["scripts"].items():
        compare(name, sample, [item["scripts"][name] for item in history
                               if item["scripts"].get(name, {}).get("inputs") == sample["inputs"]
                               and item["scripts"][name]["output"] == sample["output"]])
    for mode in ("debug", "release"):
        run = current[mode]
        matching = [item[mode] for item in history if item[mode]["workload"] == run["workload"]
                    and item[mode].get("cpu") == run.get("cpu")]
        if "setup" in run:
            setup = run["setup"]
            compare(f"{mode} setup", setup, [item["setup"] for item in matching if "setup" in item
                                            and item["setup"]["packages"] == setup["packages"]
                                            and item["setup"]["compiler"] == setup["compiler"]])
        for step in ("build", "validation", "native"):
            compare(f"{mode} {step}", run[step], [item[step] for item in matching if same_phase(run, item, step)])


def warm_native(sample):
    cache = sample.get("compiler", {})
    return cache.get("calls", 0) > 0 and cache["hits"] >= 0.95 * cache["calls"]


def native_trend(mode, run, history):
    """Compare two disjoint windows of warm runs on the same runner CPU model."""
    cpu = run.get("cpu")
    if not cpu:
        return

    if not warm_native(run["native"]):
        return
    samples = [run["native"]]
    for item in history:
        old = item[mode]
        if (old.get("cpu") == cpu and old["workload"] == run["workload"]
                and same_phase(run, old, "native") and warm_native(old["native"])):
            samples.append(old["native"])
    times = [sample["elapsed_seconds"] for sample in samples]
    if len(times) >= 3:
        summary = percentiles(times)
        hits = sum(sample["compiler"]["hits"] for sample in samples)
        calls = sum(sample["compiler"]["calls"] for sample in samples)
        print(f"\n{mode.capitalize()} on {cpu} across {len(times)} matching warm commits had "
              f"a native median of {summary['median']:.2f} s and P90 of {summary['p90']:.2f} s "
              f"with {hits}/{calls} compiler hits ({100 * hits / calls:.1f}%).")
    if len(times) < 6:
        print(f"\n{mode.capitalize()} native trend needs six matching warm commits on this CPU model "
              f"({len(times)} available).")
        return
    recent, earlier = median(times[:3]), median(times[3:6])
    print(f"\n{mode.capitalize()} warm native median on this CPU model changed from {earlier:.2f} s "
          f"to {recent:.2f} s ({delta(recent, earlier)}) across two groups of three matching commits.")
    if earlier > 0 and recent * 10 >= earlier * 11:
        print("\n**Review gradual native slowdown.** Repeat the current commit and compare fixture durations.")


def native_diagnostics(mode, run, old):
    sample = run["native"]
    fixtures = sample.get("fixture_groups")
    if fixtures:
        print(f"\n#### {mode.capitalize()} native fixtures")
        print("\n| Family | Fixtures | Median s | P90 s | Worker seconds |")
        print("|---|---:|---:|---:|---:|")
        for family, group in sorted(fixtures.items(), key=lambda item: -item[1]["seconds"]):
            print(f"| {family} | {group['count']} | {group['median']:.2f} | {group['p90']:.2f} | {group['seconds']:.2f} |")
        print("\nWorker seconds include probe builds and simulation. Parallel fixtures overlap.")
    groups = sample.get("probe_groups")
    if groups:
        print(f"\n#### {mode.capitalize()} probe builds")
        print("\n| Family | Builds | Hits | Misses | Worker seconds |")
        print("|---|---:|---:|---:|---:|")
        for family, group in sorted(groups.items(), key=lambda item: -item[1]["seconds"]):
            print(f"| {family} | {group['builds']} | {group['hits']} | {group['misses']} | {group['seconds']:.2f} |")
        print("\nWorker seconds sum overlapping Makefile generation, compilation and linking.")
    stats = sample.get("compiler")
    if not stats or not stats["calls"]:
        return
    misses = stats["calls"] - stats["hits"]
    print(f"\n{mode.capitalize()} native compilation had {misses} misses in {stats['calls']} cacheable calls.")
    if misses >= 10 and misses >= 0.1 * stats["calls"]:
        print("Review `native-compiler.log` for repeated misses before interpreting elapsed time.")
    if old.get("workload") != run["workload"] or old.get("cpu") != run.get("cpu") or not same_phase(run, old, "native"):
        return
    previous = old["native"]
    if not warm_native(sample) or not warm_native(previous):
        return
    baseline = previous["elapsed_seconds"]
    if baseline > 0 and sample["elapsed_seconds"] >= max(baseline * 1.2, baseline + 5):
        print(f"\n**Warm native slowdown in {mode}** against the previous matching run. "
              "Repeat this commit to check for runner variation.")


def report(current, prior):
    print("### Performance")
    print(f"Commit `{current['commit'][:12]}`")
    if prior:
        print(f"compared with `{prior['commit'][:12]}` where inputs match.")
    print("\n| Check | Wall s | Change | CPU s | Change | Peak MiB | Change |")
    print("|---|---:|---:|---:|---:|---:|---:|")

    def row(label, sample, previous):
        elapsed, peak = sample["elapsed_seconds"], sample["peak_rss_kib"]
        print(f"| {label} | {elapsed:.3f} | {delta(elapsed, previous.get('elapsed_seconds'))} "
              f"| {sample['cpu_seconds']:.3f} | {delta(sample['cpu_seconds'], previous.get('cpu_seconds'))} "
              f"| {peak / 1024:.1f} | {delta(peak, previous.get('peak_rss_kib'))} |")

    for name, sample in current["scripts"].items():
        old = prior.get("scripts", {}).get(name, {})
        if old.get("inputs") != sample["inputs"]:
            old = {}
        elif old["output"] != sample["output"]:
            raise ValueError(f"{name}: identical benchmark input produced different output")
        row(name, sample, old)
    for mode in ("debug", "release"):
        run = current[mode]
        old = prior.get(mode, {})
        if old.get("workload") != run["workload"] or old.get("cpu") != run.get("cpu"):
            old = {}
        for step in ("build", "validation", "native"):
            previous = old[step] if old and same_phase(run, old, step) else {}
            row(f"{mode} {step}", run[step], previous)
    shards = current["debug"]["native"].get("shard_seconds")
    if shards:
        print(f"\nDebug batches took {shards[0]:.2f} s and {shards[1]:.2f} s. "
              "Native wall time uses the longer batch. CPU and cache counts sum both runners. "
              "Setup, build and receiver timings refer to the first runner.")
    print("\n| Mode | Framework cache | Compiler hits | Previous hits |")
    print("|---|---|---:|---:|")

    def rate(stats):
        if not stats["calls"]:
            return "—"
        hits = f"{stats['hits']}/{stats['calls']} ({100 * stats['hits'] / stats['calls']:.1f}%)"
        if stats.get("incremental_hits"):
            hits += f", including {stats['incremental_hits']} from incremental storage"
        return hits

    for mode in ("debug", "release"):
        run, old = current[mode], prior.get(mode, {})
        comparable = old.get("workload") == run["workload"] and all(
            same_phase(run, old, step) for step in ("build", "native"))
        previous = rate(old["compiler"]) if comparable else "—"
        print(f"| {mode} | {run['framework']} | {rate(run['compiler'])} | {previous} |")
    print("\nPeak memory is the largest process RSS. Timings are advisory.")
    if any("setup" in current[mode] for mode in ("debug", "release")):
        print("\n| Mode | Setup s | Ubuntu packages | ARDORA compiler cache |")
        print("|---|---:|---|---|")
        for mode in ("debug", "release"):
            setup = current[mode].get("setup")
            if setup:
                print(f"| {mode} | {setup['elapsed_seconds']} | {setup['packages']} | {setup['compiler']} |")
        print("\nSetup covers package installation, concurrent source checkouts and cache restores. "
              "A partial package hit fetched missing archives. A fallback refreshed the package lists.")

    history = previous_commits(current, prior)
    for mode in ("debug", "release"):
        native_diagnostics(mode, current[mode], prior.get(mode, {}))
        native_trend(mode, current[mode], history)
        cpu = current[mode].get("cpu")
        previous_cpu = prior.get(mode, {}).get("cpu")
        if cpu:
            change = f" (previously {previous_cpu})" if previous_cpu and previous_cpu != cpu else ""
            print(f"\n{mode.capitalize()} runner CPU {cpu}{change}.")

    sustained_changes(current, history)
    return history


def script_samples(path):
    report = json.loads(path.read_text())
    # Keep one median per checked workload. An environment change starts a
    # new comparison, even if the script produced the same text.
    environment = report["environment"]
    return {
        name: dict(elapsed_seconds=case["median"]["elapsed_s"], cpu_seconds=case["median"]["cpu_s"],
                   peak_rss_kib=case["median"]["peak_rss_kib"], output=case["stdout_sha256"],
                   inputs=[report["schema"], report["repeats"], environment, case["input_sha256"]])
        for name, case in report["workloads"].items()
    }


def fleet_report(path):
    """The scheduled fleet experiment times whole processes separately from fixture builds."""
    data = json.loads(path.read_text())
    print("\n### DTN fleet load\n")
    print("Medians include launcher and network initialization. Each active vessel has one shore link.")
    print("\n| Vessels | Active | Records per sender | Events | Peak bytes per sender | Wall s | CPU s | Peak MiB |")
    print("|---:|---:|---:|---:|---:|---:|---:|---:|")
    for case, sample in sorted(data["summary"].items(), key=lambda item: tuple(map(int, item[0].split("-")))):
        vessels, active, records = case.split("-")
        print(f"| {vessels} | {active} | {records} | {sample['events']} | {sample['stored_per_sender_B']} "
              f"| {sample['elapsed_s']:.3f} | {sample['cpu_s']:.3f} | {sample['rss_kib'] / 1024:.1f} |")
    return data


def main():
    if sys.argv[1] == "measure":
        measure(Path(sys.argv[2]), sys.argv[3:])
        return
    if sys.argv[1] != "report":
        sys.exit("Expected measure or report")
    folder, history = map(Path, sys.argv[2:])
    expected = None
    debug = [folder / "verification-debug"]
    if os.environ.get("FULL_NATIVE") == "true":
        expected = (folder / "script-benchmarks/fixtures.txt").read_text().splitlines()
        debug = [folder / "verification-debug-1", folder / "verification-debug-2"]
    current = dict(commit=os.environ["GITHUB_SHA"],
                   scripts=script_samples(folder / "script-benchmarks/script-benchmarks.json"),
                   debug=simulation(*debug, expected=expected),
                   release=simulation(folder / "verification-release", expected=expected))
    prior = json.loads(history.read_text()) if history.exists() else {}
    current["history"] = report(current, prior)
    fleet = folder / "verification-release/fleet/fleet.json"
    if fleet.is_file():
        current["fleet"] = fleet_report(fleet)
    history.parent.mkdir(parents=True, exist_ok=True)
    history.write_text(json.dumps(current, indent=2) + "\n")


if __name__ == "__main__":
    main()
