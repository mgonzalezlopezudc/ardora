#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check all hops against independently packed bytes and arrival times."""

import argparse
import json
import re
import struct
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent


def require(cond, detail):
    if not cond:
        raise ValueError(detail)


def matched_fixed(rows, log):
    """Single lossless service with the same three serialization boundaries."""
    raw = struct.pack(">BBBBIIIQiII", 2, 1, 1, 1, 512, 1, 1, 10**9, 15000, 1, 1)
    air = round((len(raw) + 5 + 63) * 8 * 1e9 / 80000)
    propagation = round(150 / 1500 * 1e9)
    first = 10**9 + air + propagation
    second = max(2 * 10**9, first) + air + propagation
    end = second + round(95 * 8 * 1e9 / 100000000) + 50
    expect = [(1, first, raw), (2, second, raw), (3, end, raw)]
    require(rows == expect, "Lossless service and INET packet path diverged")
    # Three acoustic transmissions including the return receipt.
    times = [
        round(float(t) * 1e9)
        for t in re.findall(r"^\*\* Event #\d+ +t=([0-9.]+) +on transmissionTimer .*?wlan", log, re.MULTILINE)
    ]
    require(times == [10**9 + air, 2 * 10**9 + air, second + air], times)
    require(
        abs(sum(t - begin for t, begin in zip(times, (10**9, 2 * 10**9, second))) * 0.5e-9 - 3 * air * 0.5e-9)
        < 1e-12,
        "Transmission energy",
    )


def run(mode, out):
    out.mkdir(parents=True)
    flags = ["-O2", "-DNDEBUG"] if mode == "release" else ["-O0", "-g"]
    exe = out / "wire"
    subprocess.run(
        [
            "c++",
            "-std=c++17",
            "-Wall",
            "-Wextra",
            "-Werror",
            *flags,
            "-I",
            HERE.parents[1] / "src",
            HERE / "wire_test.cc",
            "-o",
            exe,
        ],
        check=True,
    )
    subprocess.run([exe], check=True)
    results = {}
    for case in [
        "Fixed",
        "Carry",
        "Retry",
        "NoShore",
        "Collision",
        "Reverse",
        "Separate",
        "Before",
        "At",
        "After",
        "AckBefore",
        "AckAt",
        "AckAfter",
    ]:
        d = out / case
        d.mkdir()
        cmd = [
            "ardora",
            "--" + mode,
            "-u",
            "Cmdenv",
            "-f",
            "path.ini",
            "-c",
            case,
            "-r",
            "0",
            "--result-dir=" + str(d),
        ]
        proc = subprocess.run(cmd, check=False, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        log = proc.stdout
        (d / "run.log").write_text(log)
        require(
            not proc.returncode
            and "Simulation time limit reached -- at t=10s" in log
            and "Calling finish()" in log
            and "undisposed object" not in log,
            d,
        )
        (sca,) = d.glob("*.sca")
        text = sca.read_text()
        require(f"attr configname {case}\n" in text and "attr runnumber 0\n" in text, d)
        stats = {
            node + "." + k: float(v)
            for node, k, v in re.findall(
                r"^scalar PacketPath\.(\w+)\.app\[0\] (uniqueRecords|late|duplicates|confirmed|lastArrival) (\S+)",
                text,
                re.MULTILINE,
            )
        }
        rows = [
            (int(role), round(float(t) * 1e9), bytes.fromhex(h))
            for role, t, h in re.findall(r"^RECEIPT (\d) (\S+) (\w+)$", log, re.MULTILINE)
        ]
        n = 0 if case in ("Collision", "Reverse") else 2 if case == "Separate" else 1
        late = case in ("At", "Before")
        shore = 0 if late or case == "NoShore" else n
        require(
            stats["auv.uniqueRecords"] == n
            and stats["buoy.uniqueRecords"] == (0 if late else n)
            and stats["shore.uniqueRecords"] == shore
            and stats["buoy.late"] == late,
            (case, stats),
        )
        require(
            stats["auv.confirmed"] == (0 if late or case in ("After", "AckBefore", "AckAt") else n)
            and stats["buoy.duplicates"] == (case == "Retry"),
            case,
        )
        for role, t, data in rows:
            source = struct.unpack_from(">I", data, 4)[0]
            require(source in range(512, 512 + n), case)
            stamp = 10**9 + (source - 512) * 50_000_000
            require(data == struct.pack(">BBBBIIIQiII", 2, 1, 1, 1, source, 1, 1, stamp, 15000, 1, 1), case)
            if role == 1:
                require(t == stamp + 10_400_000 + (100_666_667 if case == "Carry" else 100_000_000), (case, t))
        if case == "Fixed":
            matched_fixed(rows, log)
        if case in ("Collision", "Reverse"):
            require(
                log.count("Reception started: attempting") == 1
                and log.count("Reception started: not attempting") == 1
                and log.count("Reception ended: unsuccessfully") == 1
                and not rows,
                case,
            )
        if case in ("Fixed", "After", "Retry", "Carry"):
            # 104 bytes per acoustic hop at 80 kbit/s. Ethernet adds 7650 ns.
            dt = 98_666_667 if case == "Carry" else 100_000_000
            require([t for role, t, _ in rows if role == 3] == [2_000_000_000 + dt + 10_400_000 + 7650], case)
        results[case] = stats
    (out / "results.json").write_text(json.dumps(results, sort_keys=True, indent=2) + "\n")
    print("Verified thirteen packet paths")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--mode", choices=("release", "debug"), required=True)
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    run(a.mode, a.output.resolve())
