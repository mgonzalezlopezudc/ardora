# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the reception-end policy beside the start-age control over 12 seconds."""
from pathlib import Path
import subprocess
import sys
import tempfile

from check_listening import read


def check(mode):
    for name, modes, success in [
        ("EndBelow", "RRRRRR", "111111"),
        ("EndEqual", "RRRRRR", "111111"),
        ("EndAbove", "RFRFRF", "111111"),
        ("EndPadded", "RRRRRR", "111111"),
        ("EndPaddedAbove", "RFRFRF", "111111"),
        ("StartNoise", "RFFRRF", "110111"),
        ("EndNoise", "RRRRRR", "111111"),
    ]:
        with tempfile.TemporaryDirectory() as output:
            subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-f", "reception-end.ini",
                            "-c", name, "-r", "0", "--result-dir=" + output],
                           cwd=Path(__file__).parent, check=True, stdout=subprocess.DEVNULL)
            data = read(Path(output))
        padded = "Padded" in name
        bits = 205 if padded else 204
        robust = 405000000 if padded else 300000000
        starts = [i * 10**9 for i in range(1, 12, 2)]
        ends = [t + (robust if m == "R" else robust // 2) + 66666667 for t, m in zip(starts, modes)]
        reverse = [(0, 1)]
        for t in ends:
            reverse.extend([(t, 2), (t + 264000000, 1)])
        for node, metric, expected in [
            ("source", "packetLengths", [(t, bits) for t in starts]),
            ("transmitter", "fastMode", [(t, int(m == "F")) for t, m in zip(starts, modes)]),
            ("feedbackSource", "dataDecoded", list(zip(ends, map(int, success)))),
            ("transmitter", "feedbackAccepted", [(t + 330666667, 1) for t in ends]),
            ("returnTransmitter", "transmissionState", reverse),
        ]:
            actual = data[node, metric + ":vector"]
            if actual != expected:
                raise ValueError(f"{name} {metric} {actual} expected {expected}")
        airtime = sum(t2 - t1 for (t1, _), (t2, _) in zip(reverse[1::2], reverse[2::2]))
        print(name, modes, success, bits * success.count("1") / 12, "bit/s", airtime / 1e9, "s return")


if __name__ == "__main__":
    check(sys.argv[1])
