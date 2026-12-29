# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare complete Cmdenv logs from runs 0 and 1 of the harbor exercises."""

import argparse
from pathlib import Path
import re

RECEPTION = re.compile(
    r"\[([\d.]+)\|VdesHarbor\.shore\.(ais|asm)App\] Received "
    r"(Message 8|ASM Message 2) from (\d+)\b.* data 484152424f52"
)
FLEET = {"AisAsmOffloading": 1, "CongestedHarbor": 12}


def observe(lines, scenario, run):
    service, message = [("ais", "Message 8"), ("asm", "ASM Message 2")][run]
    offered = {244001001 + i: 132 + i * 0.025 for i in range(FLEET[scenario])}
    delays = {}
    ready = complete = False
    for line in lines:
        if line.startswith("Preparing for running configuration "):
            if ready or line.strip() != f"Preparing for running configuration {scenario}, run #{run}...":
                raise ValueError("Expected one log for the selected scenario and run")
            ready = True
        if line.strip() == "End.":
            complete = True
        match = RECEPTION.fullmatch(line.strip())
        if match:
            time, app, kind, sender = match.groups()
            sender = int(sender)
            if (app, kind) != (service, message) or sender not in offered or sender in delays:
                raise ValueError(f"Unexpected or duplicate reception for {sender}")
            delays[sender] = float(time) - offered[sender]
            if delays[sender] < 0:
                raise ValueError("Reception precedes submission")
    if not (ready and complete and delays):
        raise ValueError("Need a complete run with at least one shore HARBOR reception")
    return delays


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", choices=FLEET)
    parser.add_argument("logs", type=Path, nargs=2)
    args = parser.parse_args()
    for run, path in enumerate(args.logs):
        with path.open() as stream:
            delays = observe(stream, args.scenario, run)
        service = ("AIS", "ASM")[run]
        print(f"{service} {len(delays)}/{FLEET[args.scenario]} received")
        for sender, delay in sorted(delays.items()):
            print(f"  {sender}  {delay * 1000:.1f} ms")


if __name__ == "__main__":
    main()
