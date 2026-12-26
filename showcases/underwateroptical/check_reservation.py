# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify slotted acoustic reservations after optical timeouts."""
import math
from pathlib import Path
import sys

from check_hybrid import campaign, read_vectors


# Bearer decisions, request slots, grant slots, completed exchanges, failures.
CASES = {
    "ReserveSurvey": ("OAO", [26], [27], [26], 0),
    "ReserveClear": ("OOO", [], [], [], 0),
    "ReserveDark": ("AAA", [7, 26, 44], [8, 27, 45], [7, 26, 44], 0),
    "ReserveLost": ("OAO", [26], [27], [], 1),
    "ReserveExpiry": ("OAO", [], [], [], 1),
    "ReserveRetry": ("OAO", [26, 29], [27], [], 1),
    "ReserveRetryDeferred": ("OAO", [26, 32], [27, 33], [], 1),
    "ReserveRetryDeferredExpiry": ("OAO", [26], [27], [], 1),
}
SLOT = 160000000
CONTROL = 130400000
DATA = 165600000


def flight_time(departure):
    # survey.trace moves north at 5 m/s from 2 to 4 s and returns by 6 s.
    north = max(0, 10 - 5 * abs(departure / 1e9 - 4))
    return round(math.hypot(10, north) / 1500 * 1e9)


def verify(directory, name):
    modes, requests, grants, completed, failed = CASES[name]
    source, logger, choices, arrivals = [], [], [], []
    received = []
    vectors = {
        ("surveyor.wlan[1].radio", "transmissionState:vector"): source,
        ("logger.wlan[1].radio", "transmissionState:vector"): logger,
        ("logger.wlan[1].radio", "receptionState:vector"): received,
        ("surveyor.app[0]", "opticalSelected:vector"): choices,
        ("logger.app[0]", "rcvdPkSeqNo:vector"): arrivals,
    }
    read_vectors(directory, vectors)

    def intervals(states, active):
        if states and states[-1][1] == active:
            raise ValueError(f"{name} unfinished acoustic burst")
        return [(t, end - t) for (t, state), (end, _) in zip(states, states[1:]) if state == active]

    sent = [(slot * SLOT, CONTROL) for slot in requests] + [((slot + 2) * SLOT, DATA) for slot in completed]
    returned = [(slot * SLOT, CONTROL) for slot in grants + [s + 4 for s in completed]]
    if intervals(source, 2) != sorted(sent) or intervals(logger, 2) != sorted(returned):
        raise ValueError(f"{name} unexpected acoustic airtime {source} {logger}")
    if intervals(received, 3) != sorted((t + flight_time(t), duration) for t, duration in sent):
        raise ValueError(f"{name} unexpected acoustic reception intervals {received}")
    if [v for _, v in choices] != [int(c == "O") for c in modes]:
        raise ValueError(f"{name} unexpected bearer decisions")
    expected = []
    for i, (decision, optical) in enumerate(choices):
        if optical:
            # At 4 s the diagonal path adds 63 ns each way, versus 44 ns on axis.
            flight = 63 if i == 1 else 44
            if decision != (1 + 3 * i) * 10**9 + 2 * (568000 + flight):
                raise ValueError(f"{name} unexpected optical probe round trip")
            expected.append((decision + 632000 + flight, i))
        else:
            if decision != (1 + 3 * i) * 10**9 + 5000000:
                raise ValueError(f"{name} expected fallback after 5 ms")
            slot = (decision + SLOT - 1) // SLOT
            if slot in completed:
                departure = (slot + 2) * SLOT
                expected.append((departure + DATA + flight_time(departure), i))
    if arrivals != expected:
        raise ValueError(f"{name} unexpected logger arrivals {arrivals}")
    scalars = next(directory.glob("*.sca")).read_text().splitlines()
    for key, count in (("Succeeded", len(completed)), ("Failed", failed)):
        if f"scalar OpticalAcousticSurvey.surveyor.wlan[1].mac reservation{key}:last {count}" not in scalars:
            raise ValueError(f"{name} unexpected reservation{key} count")
    print(name, modes, len(requests), "requests", len(completed), "completed", len(arrivals), "delivered")


def main(root):
    for name, directory in campaign(root, CASES):
        verify(directory, name)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
