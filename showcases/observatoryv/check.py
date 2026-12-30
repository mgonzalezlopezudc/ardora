# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build controls, freeze the inventory and replay the matched study."""
import argparse
import concurrent.futures
import hashlib
import json
import subprocess
import sys
import time
from pathlib import Path

from verify import verify

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

HEADERS = ROOT / "src/ardora/applications/observatoryv"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mode", choices=["release", "debug"], required=True)
    parser.add_argument("--study", action="store_true")
    add_jobs(parser)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    days = 180 if args.study else 3
    seeds = list(range(800, 812)) if args.study else [799]
    files = [*HEADERS.glob("*.h"), HEADERS.parent/"observatoryfleet/FleetEnvironment.h",
             *HERE.glob("*.cc"), *HERE.glob("*.py"), ROOT/"audit/ocean/iv/window/sites.csv",
             ROOT/"tests/module/data/acoustic-generated/relay/playback/links.csv"]
    manifest = dict(days=days, seeds=seeds, mode=args.mode, compiler=subprocess.check_output(
        ["c++", "--version"], text=True).splitlines()[0],
        sha256={str(f.relative_to(ROOT)): hashlib.sha256(f.read_bytes()).hexdigest() for f in files})
    (out/"manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
    flags = ["-O3"] if args.mode == "release" else ["-O0", "-g", "-D_GLIBCXX_ASSERTIONS"]

    def build(name):
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", *flags,
                        "-I", ROOT/"src", HERE/(name+".cc"), "-o", out/name], check=True)

    def simulate(case):
        seed, policy = case
        args = [out/"study", str(seed), str(policy), str(days)]
        if case == (seeds[0], 3):
            args.append(out)
        return subprocess.check_output(args, text=True).splitlines()

    names = ["controls", "channel_test", "fleet_test", "peer", "study"]
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(build, names))
        with (out/"checks.txt").open("w") as log:
            for name in names[:3]:
                subprocess.run([out/name], stdout=log, check=True)
            subprocess.run([sys.executable, HERE/"peer.py", out/"peer"], stdout=log, check=True)
        start = time.monotonic()
        cases = [(s, p) for s in seeds for p in range(4)]
        with (out/"runs.csv").open("w") as stream:
            for i, (header, row) in enumerate(pool.map(simulate, cases)):
                if not i:
                    print(header, file=stream)
                print(row, file=stream, flush=True)
        print(f"Simulation wall time {time.monotonic()-start:.2f} s (worker limit {args.jobs})")
    verify(out)


if __name__ == "__main__":
    main()
