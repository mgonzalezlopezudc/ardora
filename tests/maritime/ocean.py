# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the underwater programme with matching libraries and archive behavioral evidence."""

import json
from pathlib import Path
import subprocess
import sys
from importlib.metadata import version

from evidence import digest

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SHOW = ROOT / "showcases"


def scenario_hashes(output):
    # Include new, uncommitted tests as well as tracked files in local campaigns.
    paths = subprocess.check_output([
        "git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--",
        "showcases/autonomousobservatory", "showcases/cooperativesensing", "showcases/acousticmodems",
        "showcases/observatoryfleet", "showcases/oceanrouting", "showcases/oceanphysics",
        "showcases/rmac", "showcases/oceanmac", "showcases/livingocean", "showcases/oceanaccess", "showcases/oceantransfer",
        "showcases/acousticchannels", "examples/acousticchannels", "examples/maritimegateway",
        "showcases/maritimecooperation", "showcases/maritimeiot",
        "showcases/underwateroptical", "examples/underwateroptical",
        "tests/validation/acoustic", "tests/maritime", "tests/ardora_jobs.py", "bin/ardora"], cwd=ROOT)
    extensions = {".cc", ".py", ".ini", ".ned", ".csv", ".xml", ".json", ".trace", ".txt", ".arr", ".env"}
    return {name: digest(ROOT / name) for name in paths.decode().split("\0")
            if (name == "bin/ardora" or Path(name).suffix in extensions)
            and not (ROOT / name).is_relative_to(output) and (ROOT / name).is_file()}


def verify_ocean(output, mode, jobs, run_command):
    root = output / "ocean"
    root.mkdir()
    environment = output / "environment.json"
    metadata = json.loads(environment.read_text())
    inputs = scenario_hashes(output)
    metadata.update(ocean_inputs=inputs, python=sys.version, numpy=version("numpy"), scipy=version("scipy"))
    environment.write_text(json.dumps(metadata, indent=2) + "\n")
    flags = ["--mode", mode]
    commands = [
        ("devices", "livingocean", ["programme.py", str(root / "devices"), *flags]),
        ("living", "livingocean", ["check.py", "--output", str(root / "living"), *flags]),
        ("cooperative", "livingocean", ["cooperative.py", str(root / "living")]),
        ("access", "oceanaccess", ["check.py", "--output", str(root / "access"), "--jobs", str(jobs), *flags]),
        ("policies", "oceanaccess", ["pilots.py", str(root / "access")]),
        ("transfer", "oceantransfer", ["check.py", str(root / "transfer"), *flags]),
        ("parity", "oceantransfer", ["compare.py", str(root / "parity"), *flags]),
        ("docking", "oceantransfer", ["dock.py", str(root / "docking"), *flags]),
        ("live", "oceanaccess", ["live.py", "--output", str(root / "live"), *flags]),
        ("sensing", "cooperativesensing", ["check.py", "--output", str(root / "sensing"), *flags]),
        ("observatory", "autonomousobservatory", ["check.py", "--output", str(root / "observatory"),
                                                 "--jobs", str(jobs), *flags]),
        ("musync", "oceanaccess", ["musync.py", "--output", str(root / "musync"), *flags]),
        *((name, name, ["check.py", "--output", str(root / name), *flags])
          for name in ("oceanmac", "rmac", "oceanrouting")),
        ("oceanphysics", "oceanphysics", ["check.py", "--output", str(root / "oceanphysics"),
                                         "--jobs", str(jobs), *flags]),
        ("fleet", "observatoryfleet", ["check.py", "--output", str(root / "fleet"), "--jobs", str(jobs), *flags]),
        ("feedback", "acousticchannels", ["check_reception_end.py", mode]),
    ]
    for name, folder, args in commands:
        run_command([sys.executable, *args], SHOW / folder, root / (name + ".log"))
    run_command(["env", f"MODE={mode}", sys.executable, "-m", "unittest", "discover", "-v"],
                SHOW / "livingocean", root / "units.log")
    for name in ("bands", "doppler", "fresh_tracking", "physical_reference"):
        run_command([sys.executable, f"check_{name}.py"], ROOT / "tests/validation/acoustic", root / (name + ".log"))
    verify_waveform(root, mode, run_command)
    report = summarize(root)
    if scenario_hashes(output) != inputs:
        raise ValueError("Ocean inputs changed during the campaign")
    for name, key in (("library", "sha256"), ("inet_library", "inet_sha256")):
        if digest(Path(metadata[name])) != metadata[key]:
            raise ValueError(f"{name} changed during the campaign")
    (output / "ocean.json").write_text(json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n")


def verify_waveform(root, mode, run_command):
    modem = SHOW / "acousticmodems"
    profile = root / "waveform"
    run_command([sys.executable, "calibration/waveform_fit.py", str(profile)], modem, root / "fit.log")
    sca, vec = profile / "run.sca", profile / "run.vec"
    run_command(["ardora", "--" + mode, "-u", "Cmdenv", "-f", "waveform-energy.ini",
                 f"--result-dir={profile}", f"--output-scalar-file={sca}", f"--output-vector-file={vec}"],
                modem, root / "waveform.log")
    for check in ("run", "negative"):
        run_command([sys.executable, f"calibration/check_waveform_{check}.py", str(sca), str(vec),
                     str(profile / "waveform-per.csv")], modem, root / f"waveform_{check}.log")


def summarize(root):
    expected = json.loads((HERE / "ocean-fingerprints.json").read_text())
    if set(expected) != {"Full", "Suppress", "Lost", "Missed", "Outage"}:
        raise ValueError("Unexpected observation fingerprint inventory")
    fingerprints = {}
    for case, baseline in expected.items():
        fingerprints[case] = digest(root / "living" / case / "observations.csv")
        if fingerprints[case] != baseline:
            raise ValueError(f"Observation stream changed in {case}")
    table = digest(root / "living/results.csv")
    if table != digest(SHOW / "livingocean/results.csv"):
        raise ValueError("Living Ocean results differ from the checked comparison")
    report = {"streams": fingerprints, "table": table}
    for study in ("transfer", "parity", "docking", "devices"):
        report[study] = json.loads((root / study / "results.json").read_text())
    report["cooperative"] = json.loads((root / "cooperative.log").read_text())
    report["policies"] = (root / "policies.log").read_text().splitlines()
    report["feedback"] = [line for line in (root / "feedback.log").read_text().splitlines()
                          if line.startswith(("End", "Start"))]
    report["access"] = (root / "access.log").read_text().splitlines()[1:]
    report["live"] = json.loads((root / "live/results.json").read_text())["cases"]
    report["sensing"] = json.loads((root / "sensing/results.json").read_text())
    del report["sensing"]["run"]
    report["observatory"] = json.loads((root / "observatory/results.json").read_text())
    report["waveform"] = (root / "waveform_run.log").read_text().splitlines()
    report["curve"] = digest(root / "waveform/waveform-per.csv")
    for name in ("musync", "fleet"):
        report[name] = json.loads((root / name / "results.json").read_text())
    for name in ("oceanmac", "rmac", "oceanrouting", "oceanphysics"):
        cases = json.loads((root / name / "results.json").read_text())["cases"]
        if name == "oceanphysics":
            if len(cases) != 7:
                raise ValueError("Unexpected replay count")
            cases = {case["config"]: case for case in cases}
        report[name] = cases
    check_membership(report)
    return report


def check_membership(report):
    # A missing case in both builds would pass a mode-to-mode diff.
    expected = {
        "musync": "Cluster MovingCluster LostReference MissingReply Sparse RejectFit",
        "oceanmac": "ScheduleLearning MissingSync LostCycle LostNeighbor Join Guard Battery AlwaysOn",
        "rmac": "Burst QueueSplit OffBand NoSchedule LostGrant RetryLimit LostData LostAck Contention Protected",
        "oceanrouting": ("RouteValley DepthVoid StaleRoute Departed Arriving EnergyCandidates EnergyReversed "
                         "Duplicate HopBound FeedbackLoss FeedbackDisabled VaprCluster VaprSplit LifetimeEnergy "
                         "LifetimeDepth Payload"),
        "oceanphysics": "Red RedCompensated Blue BlueCompensated Constant ConstantCompensated SuddenCompensated",
        "fleet": "Periodic Adaptive Resilient Healthy Blackout DeadReckoning PeerFix Isolated LowPower",
        "devices": "array12x12 array48x24 array48x48 devices holdout noise quantities",
        "transfer": ("AcousticOnly EarlyData ExactExpiry FalseWake Handover Harvest Induction Interrupted "
                     "LateOptical LateSuccess LostProgress MissedCall MissingBurst MissingLast MissingMiddle "
                     "MissingSuccess NoHarvest NoRetries ReceiverRestart Restart Scheduled SenderCrash "
                     "StopAndWait Transfer Wake WrongAddress"),
        "parity": "EraseOne EraseTail EraseTwo Parity Selective SelectiveLoss Unprotected",
        "docking": "DockDirect DockFull DockLong DockShort",
        "live": ("LiveSync LiveMoving LiveLost LiveWake LiveReserved LiveNoGrant LiveWakeSeparate "
                 "LiveNoSchedule LiveNoAck LiveRoute LiveDuplicate LiveDepth LiveStale LiveEnergy LiveLowEnergy"),
        "sensing": ("MovingAnchor MovingAnchorCoplanar Connected Partitioned ShortAge Loss MultiChannel "
                    "WrongChannel NetworkManagement MismatchedRead"),
        "cooperative": "Collide Full Lost Missed positionM",
    }
    for study, cases in expected.items():
        if not isinstance(report[study], dict) or set(report[study]) != set(cases.split()):
            raise ValueError(f"Unexpected {study} case inventory")
    controls = report["observatory"]
    if (len(controls) != 12 or {r["config"] for r in controls} !=
            {"Survey", "ShortContact", "MissedSync", "Stale", "Fresh", "Reserve"} or
            len({r["input_W"] for r in controls}) != 7):
        raise ValueError("Missing observatory controls")
    feedback = "EndBelow EndEqual EndAbove EndPadded EndPaddedAbove StartNoise EndNoise"
    if sorted(line.split()[0] for line in report["feedback"]) != sorted(feedback.split()):
        raise ValueError("Missing or unexpected receiver comparison")
    if report["access"][-1:] != ["PASS 48 acoustic trials"]:
        raise ValueError("Incomplete acoustic access trials")
    if len(report["policies"]) != 12 or len(set(report["policies"])) != 12:
        raise ValueError("Incomplete policy comparison")
