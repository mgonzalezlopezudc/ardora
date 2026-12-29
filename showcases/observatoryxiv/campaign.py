# SPDX-License-Identifier: LGPL-3.0-or-later
"""Native controls, outage schedules and evidence checks for Observatory XIV."""
import itertools
import json
import os
from pathlib import Path
import platform
import re
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime")]
from evidence import digest, result_metadata
from research import environment
from showcases.observatoryxiii.run import STOP, check, inputs as inherited_inputs

POLICIES = ("existing", "coast", "bounded", "adaptive")
OUTAGES = tuple(map("".join, itertools.product("EL", repeat=3)))
CASES = ("CoastRestore", "NoCoast", "Healthy", "ShipDelay", "Exhausted", "Limited", "Stale", *OUTAGES)
DESIGN = tuple(itertools.product(CASES, POLICIES))
ALLOWANCE = {"Exhausted": 0, "Limited": 3500}


def windows(case, policy):
    closed = (0, 1)
    if case in OUTAGES:
        coast, sat, dtn = [(64, 76) if letter == "E" else (98, 110) for letter in case]
    else:
        coast = sat = dtn = (64, 90)
        if case == "CoastRestore":
            coast = (74, 90)
        elif case in ("NoCoast", "ShipDelay"):
            coast = closed
        elif case == "Stale":
            coast, sat, dtn = (98, 110), closed, closed
    if policy == "coast":
        sat = dtn = closed
    return dict(ter=coast, sat=sat, dtn=dtn)


def command(mode, case, policy, work):
    flags = [f'--*.gateway.app[0].waitPolicy="{policy}"']
    if policy == "coast":
        flags.extend(f'--*.gateway.app[0].{path}Availability="0s 1s"' for path in ("sat", "dtn"))
    return ["ardora", "--" + mode, "-u", "Cmdenv", "-c", "Wait" + case, "-r", "0", *flags, f"--result-dir={work}"]


def inputs():
    source = ROOT / "src/ardora/applications/maritimedtnvde"
    paths = (HERE / "campaign.py", HERE / "omnetpp.ini", HERE / "WaitingGateway.ned",
             source / "MarineWaitingPolicy.h", source / "MarineDtnMultiBearerGateway.cc")
    return inherited_inputs() | {str(p.relative_to(ROOT)): digest(p) for p in paths}


def build_context(mode):
    env = environment(mode)
    config = Path(subprocess.check_output(["opp_configfilepath"], text=True).strip()).read_text()
    compiler = shlex.split(re.search(r"^CXX\s*=\s*(.+)", config, re.M)[1])
    defs = (Path(os.environ["INET_ROOT"]) / "src/inet/common/INETDefs.h").read_text()
    version = int(re.search(r"#define INET_VERSION\s+(\w+)", defs)[1], 0)
    patch = int(re.search(r"#define INET_PATCH_LEVEL\s+(\w+)", defs)[1], 0)
    info = Path("/proc/cpuinfo")
    cpu = next((line.split(":", 1)[1].strip() for line in info.read_text().splitlines()
                if line.startswith("model name")), "") if info.exists() else ""
    env.update(inputs=inputs(), system=platform.platform(), cpu=cpu or platform.processor(), threads=os.cpu_count(),
               compiler=subprocess.check_output([*compiler, "--version"], text=True).splitlines()[0],
               inet=f"{version >> 8}.{version & 255}.{patch}")
    return env


def native_files(case):
    return ["Wait" + case + suffix for suffix in (".sca", ".vec", ".csv", "-dtn.csv")] + ["simulation.log", "choices.csv"]


def simulate(out, mode):
    out.mkdir(parents=True, exist_ok=False)
    env = build_context(mode)
    (out / "environment.json").write_text(json.dumps(env, indent=2))
    runs = []
    for case, policy in DESIGN:
        work = out / case / policy
        work.mkdir(parents=True)
        args = command(mode, case, policy, work)
        print(mode, case, policy, flush=True)
        with (work / "simulation.log").open("w") as log:
            subprocess.run(args, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
        hashes = {f: digest(work / f) for f in native_files(case)}
        runs.append(dict(scenario=case, policy=policy, command=args, metadata=result_metadata(work), hashes=hashes))
        (out / "runs.json").write_text(json.dumps(runs))
    check(inputs() == env["inputs"] and all(digest(Path(env[key])) == env[key + "_sha256"]
                                           for key in ("binary", "inet_binary")), "Changed simulation inputs")


def verify(out):
    env = json.loads((out / "environment.json").read_text())
    runs = json.loads((out / "runs.json").read_text())
    check(env["inputs"] == inputs() and env["mode"] in ("release", "debug")
          and tuple((r["scenario"], r["policy"]) for r in runs) == DESIGN, "Incomplete or incompatible study")
    for run in runs:
        case, policy = run["scenario"], run["policy"]
        work = out / case / policy
        meta = result_metadata(work)
        check((meta["config"], meta["run"], meta["seed"], meta["horizon_s"]) == ("Wait" + case, 0, 0, str(STOP))
              and meta == run["metadata"] and run["command"][:-1] == command(env["mode"], case, policy, work)[:-1]
              and run["hashes"] == {f: digest(work / f) for f in native_files(case)},
              f"{case}/{policy}: changed native evidence")
    return env, runs
