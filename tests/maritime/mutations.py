"""Inject one fault at a time into a private copy of a built ARDORA tree."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
GATEWAY = "protocol/maritime/MarineVdeTerGateway"
RETUNE = "protocol/ais/M13716AisGmskRetune"
# Require a specific failure. A compile error or a crashed simulator is inconclusive.
FAULTS = [
    ("deadline", "linklayer/janus/JanusMac.cc", "transmission->getStartTime() + singleRepeat->schedule.interval;",
     "transmission->getStartTime() + singleRepeat->schedule.interval + SimTime(1, SIMTIME_NS);",
     "protocol/janus/JanusScheduledService", "departures == std::vector<simtime_t>(times)"),
    ("peak", "physicallayer/wireless/vdes/VdeSatBulletinDetector.cc", "score > best[code]",
     "score >= best[code]", "unit/VdeSatBulletinDetector_1", "Wrong per-code winner"),
    ("payload", "linklayer/vdes/ter/VdeSocket.cc", "request->setPayload(i, payload[i]);",
     "request->setPayload(i, payload[i] ^ (i == 0));", GATEWAY, "Observation bytes differ"),
    ("ack", "linklayer/vdes/ter/VdeTerShortAccess.cc", "expired(request) ? VDE_EXPIRED : VDE_NO_ACK",
     "expired(request) ? VDE_EXPIRED : VDE_SUCCESS", GATEWAY, "Reverse ACK loss failed"),
    ("counter", "applications/ais/AisNmeaRecorder.cc", 'recordScalar("unsupportedBandReports", unsupportedBandReports);',
     'recordScalar("unsupportedBandReports", unsupportedBandReports * 10);', RETUNE, "Expected one unsupported-band report"),
]


def run(root, mode, fixture, log, diagnostic=None):
    path = ROOT / "tests" / (fixture + ".test")
    env = dict(os.environ, MODE=mode, ARDORA_ROOT=str(root))
    with log.open("w") as stream:
        result = subprocess.run([root / "tests/run-test", path], env=env, stdout=stream, stderr=subprocess.STDOUT)
    output = log.read_text()
    if diagnostic is None:
        if result.returncode or f"*** {path.name}: PASS" not in output or "SKIPPED: 0" not in output:
            raise RuntimeError(f"Control did not pass, see {log}")
    else:
        # OMNeT++ classifies a post-run comparison failure as ERROR.
        verdict = "ERROR" if fixture == RETUNE else "FAIL"
        if result.returncode != 1 or diagnostic not in output or f"Aggregate result: {verdict}" not in output:
            raise RuntimeError(f"Fault survived or failed unexpectedly, see {log}")
    print(f"{mode} {log.stem} {'detected' if diagnostic else 'passed'}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["debug", "release"], required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if os.environ.get("ARDORA_ROOT") != str(ROOT):
        parser.error("Source this checkout's setenv first")
    mode = args.mode
    output = args.output.resolve()
    if output.is_relative_to(ROOT / "src") or output.is_relative_to(ROOT / "out"):
        parser.error("Choose an output outside src and out so the private build cannot copy itself")
    output.mkdir(parents=True)
    # Copy ordinary files, including generated headers and the existing object
    # cache. Incremental builds and hard-linked library targets stay private.
    with tempfile.TemporaryDirectory(dir=output) as temp:
        tree = Path(temp) / ROOT.name
        tree.mkdir()
        # Compiler dependency records may refer to a sibling INET checkout.
        inet = Path(os.environ["INET_ROOT"])
        if inet.parent == ROOT.parent:
            (tree.parent / inet.name).symlink_to(inet)
        for folder in ("examples", "showcases", "tutorials", "tests/validation"):
            (tree / folder).parent.mkdir(exist_ok=True)
            (tree / folder).symlink_to(ROOT / folder)
        for file in ("bin/ardora", ".nedfolders", "tests/run-test"):
            (tree / file).parent.mkdir(exist_ok=True)
            shutil.copy2(ROOT / file, tree / file)
        shutil.copytree(ROOT / "src", tree / "src", ignore=shutil.ignore_patterns("*.so", "*.profraw"))
        for cache in (ROOT / "out").glob(f"*-{mode}/src"):
            shutil.copytree(cache, tree / cache.relative_to(ROOT))

        def build(name):
            with (output / f"{name}.build").open("w") as stream:
                subprocess.run(["make", "-C", tree / "src", "-j4", f"MODE={mode}"],
                               check=True, stdout=stream, stderr=subprocess.STDOUT)

        build("control")
        for fixture in dict.fromkeys(row[4] for row in FAULTS):
            run(tree, mode, fixture, output / f"{Path(fixture).name}.log")
        for name, file, before, after, fixture, diagnostic in FAULTS:
            source = tree / "src/ardora" / file
            original = source.read_text()
            if original.count(before) != 1:
                raise ValueError(f"{name} requires exactly one match in {file}")
            source.write_text(original.replace(before, after))
            build(name)
            run(tree, mode, fixture, output / f"{name}.log", diagnostic)
            # Writing the original back invalidates this fault's objects for
            # the next incremental build.
            source.write_text(original)


if __name__ == "__main__":
    main()
