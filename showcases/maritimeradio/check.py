#!/usr/bin/env python3
"""Check independent codec vectors and both sides of each radio service."""
import argparse
import math
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MODEL = ROOT / "src/ardora/applications/maritimeradio"


def check(actual, expected, label):
    if actual != expected and not (isinstance(actual, float) and math.isclose(actual, expected, rel_tol=0, abs_tol=1e-9)):
        raise ValueError(f"{label} expected {expected}, got {actual}")


def run(config, mode, root):
    dest = root / config
    dest.mkdir()
    with (dest / "run.log").open("w") as log:
        subprocess.run([ROOT / "bin/ardora", "--" + mode, "-u", "Cmdenv", "-c", config,
                        "-r", "0", f"--result-dir={dest}"], cwd=HERE, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
    output = (dest / "run.log").read_text()
    if "Simulation time limit reached -- at t=620s" not in output or "Calling finish()" not in output:
        raise ValueError(f"{config} did not reach the observation horizon")
    path, = dest.glob("*.sca")
    lines = path.read_text().splitlines()
    for attr in [f"configname {config}", "runnumber 0", "seedset 1"]:
        if f"attr {attr}" not in lines:
            raise ValueError(f"{config} scalar metadata mismatch at {attr}")
    result = {}
    for line in lines:
        if line.startswith("scalar "):
            _, node, name, value = line.split()
            result[node.split(".")[-1], name] = float(value)
    return result


def check_calls(mode, root):
    # name, transmitted requests, actual replies, lost, working channel, refused, exhausted
    for case, attempts, replies, lost, channel, refused, unanswered in [
        ("Call", 1, 1, 0, 8, 0, 0), ("ChannelBusy", 1, 1, 0, 8, 0, 0),
        ("Unable", 1, 1, 0, 0, 1, 0), ("LostReply", 2, 2, 1, 8, 0, 0),
        ("NoReply", 2, 2, 2, 0, 0, 1), ("WrongAddress", 2, 0, 0, 0, 0, 1),
    ]:
        result = run(case, mode, root)
        for key, expected in {
            ("caller", "requests"): attempts, ("callee", "replies"): replies,
            ("caller", "lostReplies"): lost, ("caller", "agreedChannel"): channel,
            ("caller", "busyReplies"): refused, ("caller", "unanswered"): unanswered,
            ("callee", "ignored"): 2 if case == "WrongAddress" else 0,
            ("callee", "agreedChannel"): 8 if replies and not refused else 0,
        }.items():
            check(result[key], expected, f"{case} {key}")
        first = result["caller", "firstTxTime"]
        last = result["caller", "lastTxTime"]
        wait = first - (5 if case == "ChannelBusy" else 1)
        if not 0.2 < wait <= 0.25:
            raise ValueError(f"{case} unexpected access wait {wait}")
        if attempts == 2 and not 300.733 < last - first < 300.784:
            raise ValueError(f"{case} unexpected retry at {last}")
        if not unanswered:
            bq = result["callee", "lastTxTime"]
            if not 6.733 < bq - last < 6.784:
                raise ValueError(f"{case} invalid response time {bq}")
            check(result["caller", "replyTime"], bq + 640 / 1200 + 0.000020, case)
        else:
            check(result["caller", "replyTime"], -1, case)
        print(f"{case:18} {attempts} calls, {replies} replies, confirmation time {result['caller','replyTime']}")


def check_broadcasts(mode, root):
    # Per receiver: first completion time, accepted, duplicates, filtered, invalid, lost.
    tex = (64.521, 1, 1, 0, 0, 0)
    tex_late = (184.521, 1, 0, 0, 0, 0)
    dat = (1.801, 1, 1, 0, 0, 0)
    dat_late = (121.801, 1, 0, 0, 1, 0)
    for case, receivers in {
        "Navtex": (tex, tex_late),
        "NavtexFilter": (tex, (-1, 0, 0, 1, 0, 0)),
        "NavtexB": (tex, tex_late),
        "NavtexD": (tex, tex_late),
        "NavtexL": (tex, tex_late),
        "NavtexWeather": ((-1, 0, 0, 2, 0, 0), (121.001 + 12 + (40 + 20 + 6) * 0.14, 1, 0, 0, 0, 0)),
        "NavtexZero": ((64.521, 2, 0, 0, 0, 0), tex_late),
        "NavtexCorrupt": ((184.521, 1, 0, 0, 1, 0), tex_late),
        "Navdat": (dat, dat_late),
        "NavdatBoundary": (dat, dat_late),
        "NavdatDrop": ((121.801, 1, 0, 0, 0, 1), dat_late),
        "NavdatCorrupt": ((121.801, 1, 0, 0, 2, 0), dat_late),
        "NavdatSelective": ((-1, 0, 0, 2, 0, 0), dat_late),
    }.items():
        result = run(case, mode, root)
        navdat = case.startswith("Navdat")
        check(result["shore", "packetsSent"], 4 if navdat else 2, case)
        output = (root / case / "run.log").read_text()
        if navdat:
            for field in ("Accepted notice 37 text=SUBJECT=COASTAL WARNING", "ORIGIN=SIMULATED PORT AUTHORITY",
                          "WRITTEN_UTC=202612261200", "REFERENCE=TEST-01", "A CORUNA APPROACH."):
                check(output.count(field), sum(r[1] for r in receivers), f"{case} {field}")
        if case in ("NavtexFilter", "NavtexB", "NavtexD", "NavtexL", "NavtexWeather", "NavtexZero"):
            effective = "E" if case in ("NavtexL", "NavtexWeather") else "none"
            label = f"NAVTEX exclusions, areas=none subjects={effective}"
            check(output.count(label), 1, f"{case} subject display")
            if case in ("NavtexFilter", "NavtexZero"):
                check(output.count("NAVTEX exclusions, areas=X subjects=none"), 1, f"{case} area display")
        length = 362 if navdat else 40 if case == "NavtexWeather" else 328
        for index, expected in enumerate(receivers):
            ship = f"vessel[{index}]"
            for name, value in zip(("firstCompleteTime", "acceptedNotices", "duplicates",
                                    "filteredNotices", "invalidPackets", "lostPackets"), expected, strict=True):
                check(result[ship, name], value, f"{case} {ship} {name}")
            check(result[ship, "outsideCoverage"], index, case)
            check(result[ship, "deliveredBytes"], expected[1] * length, case)
        print(f"{case:18} first complete notice at {receivers[0][0]}, {receivers[1][0]} s")


def check_bad_settings(mode, root):
    # The two 400 ms packets have to clear before the next broadcast.
    for name, argument, diagnostic in [
        ("Overlap", "--*.shore.interval=799ms", "Notice exceeds the interval between broadcasts"),
        ("BadShip", "--*.shore.destination=1234", "Invalid coastal broadcast schedule, address or message number"),
    ]:
        dest = root / name
        dest.mkdir()
        result = subprocess.run([ROOT / "bin/ardora", "--" + mode, "-u", "Cmdenv", "-c", "Navdat",
                                 "-r", "0", argument, f"--result-dir={dest}"],
                                cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        (dest / "run.log").write_text(result.stdout)
        if result.returncode == 0 or f"Error: {diagnostic}" not in result.stdout:
            raise ValueError(f"{name} expected rejection, see {dest / 'run.log'}")
        print(f"{name:18} rejected as expected")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    root = Path(tempfile.mkdtemp(prefix="ardora-radio-"))
    print(f"Saving {args.mode} results to {root}", flush=True)
    with tempfile.TemporaryDirectory() as work:
        binary = Path(work) / "check-codecs"
        subprocess.run(["c++", "-std=c++17", "-I", ROOT / "src", HERE / "check_codecs.cc",
                        MODEL / "RoutineDscCodec.cc", MODEL / "CoastalNotice.cc", "-o", binary], check=True)
        subprocess.run([binary], check=True)
    check_calls(args.mode, root)
    check_broadcasts(args.mode, root)
    check_bad_settings(args.mode, root)


if __name__ == "__main__":
    main()
