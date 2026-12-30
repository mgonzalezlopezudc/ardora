"""Schedule independent invocations of tests/run-test with bounded concurrency."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack, nullcontext
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time


def longest_first(files, history):
    # Old measurements are hints. Only the caller selects files and repetitions.
    durations = {}
    for line in history:
        row = json.loads(line)
        seconds = row["elapsed_s"]
        if row["exit"] == 0 and math.isfinite(seconds) and seconds >= 0:
            durations[row["fixture"]] = seconds
    # Start new fixtures early so failures surface promptly. A measured zero still comes last.
    return sorted(files, key=lambda path: -durations.get(path, math.inf))


def generate_batch(files, directory):
    # opp_test maps the basename to an identifier. Keep repetitions and
    # ambiguous names on the isolated path so they cannot overwrite each other.
    counts = Counter(Path(path).name for path in files)
    batch = [path for path in files if counts[Path(path).name] == 1
             and re.fullmatch(r"[a-zA-Z0-9_]+\.test", Path(path).name)]
    if not batch:
        return set()
    result = subprocess.run(["opp_test", "gen", "-w", directory, *map(os.path.abspath, batch)])
    # Retry individually on errors to retain per-fixture diagnostics and --keep-going.
    return set(batch) if result.returncode == 0 else set()


def vdes_probes(generated, directory, suite, cleanup):
    """Share only identical, include-only probes from this batch and suite."""
    mode = os.environ.get("MODE") or "debug"
    if sys.platform != "linux" or mode not in ("debug", "release") or not shutil.which("flock"):
        return {}
    groups = {}
    for path in sorted(generated):
        fixture = Path(path)
        if fixture.is_symlink() or fixture.parent.resolve() != suite:
            continue
        case = Path(directory) / fixture.stem
        # A local header could shadow the suite header. Exclude custom build
        # inputs, scripts and nested files as well as extra translation units.
        if case.is_symlink() or not (case / "test.cc").is_file():
            continue
        if any(f.is_symlink() or not f.is_file() or (f.name != "test.cc" and f.suffix not in (".ini", ".ned"))
               for f in case.iterdir()):
            continue
        source = (case / "test.cc").read_bytes()
        groups.setdefault(source, []).append(path)

    probes = {}
    for source, paths in groups.items():
        match = re.fullmatch(rb'#include "(\w+TestSupport\.h)"\s*', source)
        if len(paths) < 2 or not match:
            continue
        header = match[1].decode("ascii")
        if not (suite / header).is_file():
            continue
        # A stable sibling preserves -I.. and compiler cache paths. Never use
        # a directory left over from an interrupted or concurrent batch.
        work = suite / f".ardora-test.{mode}.probe.{header}"
        try:
            work.mkdir(mode=0o700)
        except FileExistsError:
            continue
        cleanup.callback(shutil.rmtree, work)
        (work / "test.cc").write_bytes(source)
        probes.update(dict.fromkeys(paths, str(work)))
    return probes


def radio_exclusions(inet):
    """Keep radio, mobility and energy models plus their common INET interfaces."""
    unused = ["ardora.visualizer"]

    def visit(folder, prefix):
        for child in sorted(folder.iterdir()):
            if not child.is_dir():
                continue
            package = prefix + child.name
            if package.endswith(".contract") or package in (
                    "clock", "common", "mobility", "power", "environment",
                    "queueing.base", "queueing.queue", "queueing.filter", "queueing.sink", "queueing.source",
                    "linklayer.base", "linklayer.acking", "linklayer.common", "networklayer.common",
                    "node.base", "physicallayer.wireless.common", "physicallayer.wireless.generic", "applications.udpapp"):
                continue
            if package in ("applications", "linklayer", "networklayer", "node",
                           "physicallayer", "physicallayer.wireless", "protocolelement", "queueing", "transportlayer"):
                visit(child, package + ".")
            else:
                unused.append("inet." + package)

    visit(inet / "src/inet", "")
    return ";".join(unused)


def launch_arguments(directory):
    """Ask the pinned INET launcher for the simulator and each argument once."""
    mode = os.environ.get("MODE") or "debug"
    launcher = Path(os.environ["INET_ROOT"]) / "bin/inet"
    if os.environ.get("TOOL") or mode not in ("debug", "release"):
        return None
    # INET runs TOOL before the actual command. NUL preserves argument boundaries.
    command = subprocess.check_output([launcher, "--" + mode], env=dict(os.environ, TOOL=r"printf %s\0"))
    if not command.endswith(b"\0") or command.startswith(b"\0"):
        raise ValueError("INET did not return a simulator command")
    path = Path(directory) / "inet.argv"
    path.write_bytes(command)
    return str(path)


def fixture_exclusions(suite, source, reduced):
    # Any suite can import a scenario network and its transitive dependencies.
    # The live adapter is a separate NED root and extends inet.emulation's ExtLowerUdp.
    # Omitting the parent package "ardora" alone does not skip this root.
    scenarios = ("ardora.examples", "ardora.showcases", "ardora.tutorials", "ardora.validation", "ardora.aisnmea")
    if any(package + "." in source for package in scenarios):
        return ""
    # Module fixtures also load scenarios by file path.
    if suite.name == "module" and re.search(
            r"inet\.node\.inet|inet\.networklayer\.configurator|visualizer|ned-path|"
            r"\b(?:examples|showcases|tutorials|validation)[./]", source, re.I):
        return ""
    # Plain opp_test activities use the generated Test network alone.
    custom_network = r"\.ned\b|ned-path|cModuleType|cChannelType|^\s*(?:%(?:prerun-command|testprog):|include\s|network\s*=)"
    if "%activity:" in source and not re.search(custom_network, source, re.M):
        return ";".join((*scenarios, "inet", "ardora"))
    return ";".join((*scenarios, reduced))


def main():
    parser = argparse.ArgumentParser(prog="tests/run-test", description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, required=True)
    parser.add_argument("--keep-going", action="store_true", help="run every fixture even after failures")
    parser.add_argument("--longest-first", type=Path, metavar="DURATIONS.jsonl",
                        help="start unmeasured fixtures first, then the rest from longest to shortest")
    parser.add_argument("--batch-generate", action="store_true", help="extract distinct fixtures together before starting workers")
    parser.add_argument("--reuse-vdes-probes", action="store_true",
                        help="extract fixtures together and reuse identical VDES probes within this batch")
    parser.add_argument("--reuse-probe-rules", action="store_true", help="reuse make rules for simple probes")
    parser.add_argument("--reuse-launcher", action="store_true", help="resolve INET launch arguments once per batch")
    parser.add_argument("--limit-ned", action="store_true", help="omit unused network definitions in ARDORA fixtures")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--durations", type=Path, help="record elapsed seconds without wrapping the simulator")
    output.add_argument("--profile", type=Path, help="write per-fixture JSON lines (Bash 5)")
    parser.add_argument("files", nargs="+", metavar="FILE.test")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    generate = args.batch_generate or args.reuse_vdes_probes
    runner = Path(__file__).with_name("run-test")
    if args.longest_first:
        with args.longest_first.open() as history:
            args.files = longest_first(args.files, history)
    destination = args.profile or args.durations
    batch = generate or args.reuse_probe_rules or args.reuse_launcher
    if not (destination or args.keep_going or batch or args.limit_ned) and (args.jobs == 1 or len(args.files) == 1):
        os.execv(runner, [runner, *args.files])

    if destination and destination.exists():
        parser.error(f"timing output already exists: {destination}")
    suites = {Path(path).resolve().parent for path in args.files}
    # opp_makemake may relativize the include paths. Share rules only for
    # sibling work directories in the same suite.
    templates = {suite: f"probe-{i}.mk" for i, suite in enumerate(sorted(suites))}
    radio = {runner.parent / folder for folder in ("unit", "module", "protocol/ais", "protocol/vdes", "protocol/janus", "protocol/ranging")}
    if args.limit_ned:
        base = "inet.examples;inet.showcases;inet.tutorials;inet.tests;inet.validation"
        reduced = radio_exclusions(Path(os.environ["INET_ROOT"])) if suites & radio else ""
    pending = iter(args.files)
    failed = threading.Event()
    lock = threading.Lock()

    def worker():
        while True:
            with lock:
                if failed.is_set() and not args.keep_going:
                    return
                path = next(pending, None)
                if path is None:
                    return
            # Keep each fixture's diagnostics together, even for verbose failures.
            phases = tempfile.NamedTemporaryFile() if args.profile else nullcontext()
            with tempfile.TemporaryFile() as log, phases as timing:
                env = os.environ.copy()
                suite = Path(path).resolve().parent
                if timing:
                    env["ARDORA_TIMING"] = timing.name
                source = ""
                if (arguments or (args.limit_ned and suite in radio)) and Path(path).is_file():
                    source = Path(path).read_text()
                if arguments and not re.search(r"^%\s*env\s*:", source, re.M):
                    env["ARDORA_INET_ARGV"] = arguments
                if args.limit_ned:
                    extra = fixture_exclusions(suite, source, reduced) if suite in radio else ""
                    exclusions = [env.get("OMNETPP_NED_PACKAGE_EXCLUSIONS"), base, extra]
                    env["OMNETPP_NED_PACKAGE_EXCLUSIONS"] = ";".join(filter(None, exclusions))
                if args.reuse_probe_rules:
                    env["ARDORA_PROBE_RULES"] = str(Path(directory) / templates[suite])
                if path in generated:
                    env["ARDORA_GENERATED_DIR"] = directory
                env.pop("ARDORA_VDES_PROBE_DIR", None)
                if path in probes:
                    env["ARDORA_VDES_PROBE_DIR"] = probes[path]
                start = time.monotonic()
                result = subprocess.run([runner, path], stdout=log, stderr=subprocess.STDOUT, env=env)
                elapsed = time.monotonic() - start
                if result.returncode:
                    failed.set()
                with lock:
                    if profile:
                        row = dict(fixture=path, elapsed_s=elapsed, exit=result.returncode)
                        lines = timing.readlines() if timing else []
                        if lines:
                            begin, build, end = map(float, lines[0].split())
                            row.update(generate_s=build - begin, build_s=end - build)
                        if len(lines) > 1:
                            row.update(json.loads(lines[1]))
                        print(json.dumps(row), file=profile, flush=True)
                    print(f"--- {path} (exit {result.returncode})", flush=True)
                    log.seek(0)
                    shutil.copyfileobj(log, sys.stdout.buffer)
                    sys.stdout.flush()

    workers = min(args.jobs, len(args.files))
    stream = destination.open("x") if destination else nullcontext()
    scratch = tempfile.TemporaryDirectory(prefix=".ardora-test.", dir=runner.parent) if batch else nullcontext()
    with stream as profile, scratch as directory, ExitStack() as cleanup, ThreadPoolExecutor(max_workers=workers) as pool:
        arguments = launch_arguments(directory) if args.reuse_launcher else None
        generated = generate_batch(args.files, directory) if generate else set()
        probes = {}
        if args.reuse_vdes_probes:
            probes = vdes_probes(generated, directory, runner.parent / "protocol/vdes", cleanup)
        futures = [pool.submit(worker) for _ in range(workers)]
        for future in futures:
            future.result()
    return int(failed.is_set())


if __name__ == "__main__":
    sys.exit(main())
