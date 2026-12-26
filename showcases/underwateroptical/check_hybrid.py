# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify probe decisions, optical echoes and end-to-end observation delivery."""
from decimal import Decimal
import json
from pathlib import Path
import sys


# O = optical, A = acoustic. Count requests actually echoed at the logger.
CASES = {
    "ProbeSurvey": ("OAO", 2),
    "ProbeAligned": ("OOO", 3),
    "ProbeDark": ("AAA", 0),
    "ProbeReverse": ("AAA", 3),
    "ProbeLate": ("AAA", 3),
    "ProbeStop": ("", 1),
    "ProbeDeadline": ("AAA", 3),
    "ProbeTick": ("OOO", 3),
    "TrackSurvey": ("OOO", 3),
    "TrackBeam": ("OAO", 2),
    "TrackAperture": ("OAO", 2),
    "TrackShort": ("OAO", 2),
    "TrackDim": ("OAO", 2),
    "TrackFull": ("OOO", 3),
    "TrackProjected": ("OAO", 2),
}


def read_vectors(directory, vectors):
    ids = {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            key = fields[2].split(".", 1)[1], fields[3]
            if key in vectors:
                ids[fields[1]] = vectors[key]
        elif fields[0] in ids:
            ids[fields[0]].append((int(Decimal(fields[2]) * 10**9), int(fields[3])))


def campaign(root, cases):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(cases):
        raise ValueError(f"{root}: incomplete configuration set")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        yield result["config"], root / result["directory"]


def verify(directory, name, expectations=None):
    expected, echoes = (CASES if expectations is None else expectations)[name]
    choices, arrivals = [], []
    frames = [[], []]
    wrong_port = []
    read_vectors(directory, {
        ("surveyor.udp", "droppedPkWrongPort:vector(count)"): wrong_port,
        ("surveyor.wlan[0].mac", "sentDownPk:vector(packetBytes)"): frames[0],
        ("surveyor.wlan[1].mac", "sentDownPk:vector(packetBytes)"): frames[1],
        ("surveyor.app[0]", "opticalSelected:vector"): choices,
        ("logger.app[0]", "rcvdPkSeqNo:vector"): arrivals,
    })
    scalars = next(directory.glob("*.sca")).read_text().splitlines()

    def count(app, key):
        return next(int(line.split()[-1]) for line in scalars if f".logger.app[{app}] {key} " in line)

    if count(1, "echoedPk:sum(packetBytes)") != 8 * echoes or count(0, "packetReceived:sum(packetBytes)") != 16 * len(expected):
        raise ValueError(f"{name} unexpected echo or observation volume")
    if [v for _, v in choices] != [int(c == "O") for c in expected] or [v for _, v in arrivals] != list(range(len(expected))):
        raise ValueError(f"{name} unexpected decisions or delivery {choices} {arrivals}")
    timeout = {"ProbeLate": 800000, "ProbeDeadline": 1136088, "ProbeTick": 1136089}.get(name, 5000000)
    probes = [(t * 10**9, 59) for t in ((1,) if name == "ProbeStop" else (1, 4, 7))]
    if name == "ProbeStop":
        # UDP closes before the reply. The resulting ICMP port-unreachable frame
        # is the only permitted extra transmission.
        if wrong_port != [(0, 0), (1001136088, 1)]:
            raise ValueError(f"{name} expected a reply to the closed socket")
        probes.append((1001136088, 79))
    for index, observed in enumerate(frames):
        requests = probes if index == 0 else []
        samples = [(t, 67) for t, optical in choices if optical == 1 - index]
        if observed != sorted(requests + samples):
            raise ValueError(f"{name} unexpected frames on wlan{index}: {observed}")
    delays = []
    for i, ((decision, optical), (arrival, _)) in enumerate(zip(choices, arrivals)):
        start = (1 + 3 * i) * 10**9
        # 71 B per probe on the wire, 1 Mbps, plus 44–63 ns of propagation each way.
        if optical:
            valid = (1136088 <= decision - start <= 1136126 and decision - start < timeout
                     and 632044 <= arrival - decision <= 632063)
        else:
            valid = decision - start == timeout and 169866667 <= arrival - decision <= 172630000
        if not valid:
            raise ValueError(f"{name} wrong decision or arrival {decision} {arrival}")
        delays.append((arrival - start) / 1e6)
    print(name, expected, echoes, delays)
    return delays


def check(root):
    return {name: verify(directory, name) for name, directory in campaign(root, CASES)}


if __name__ == "__main__":
    check(Path(sys.argv[1]))
