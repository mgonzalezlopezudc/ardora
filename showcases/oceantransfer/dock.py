# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check admission after clearing the berth and integrate energy through 40 s."""

import argparse
import json
from pathlib import Path
import subprocess

from check import HERE, NS, Run, check

HORIZON = 40 * NS
CAPS = {"DockShort": 4.85, "DockLong": 4.86, "DockFull": 5, "DockDirect": None}


def integrate(points, end):
    check(points[0][0], 0)
    return sum(power * (min(stop, end) - start) / NS
               for (start, power), (stop, _) in zip(points, points[1:] + [(end, 0)]) if start < end)


def verify(run):
    app, store = "second.app[0]", "second.energyStorage"
    cap = CAPS[run.case]
    direct = cap is None
    initial = 70 if direct else 30
    demand = run.vector(store, "powerConsumption")
    supply = run.vector(store, "powerGeneration")

    def battery(t):
        return initial + integrate(supply, t) - integrate(demand, t)

    # This profile stays below capacity and above depletion throughout.
    for t, measured in run.vector(store, "residualEnergyCapacity"):
        check(abs(measured - battery(t)) < 2e-6, True)
    required = run.vector(app, "missionEnergyRequired")
    available = run.vector(app, "missionEnergyAvailable")
    check([t for t, _ in available], [t for t, _ in required])
    check([j for _, j in required], [55] if direct else [55, 46.775])
    for t, j in available:
        check(abs(j - battery(t)) < 2e-6, True)
    check(run.values(app, "dockMessageSent"), [] if direct else [1, 3, 5])
    check(run.values(app, "dockMessageReceived"), [] if direct else [2, 4])
    if direct:
        check(supply, [(0, 0)])
        check(run.vector(app, "selectedChargeDuration"), [])
    else:
        confirmed = run.vector(app, "dockMessageReceived")[-1][0]
        check([(t, round(s * NS)) for t, s in run.vector(app, "chargeTimeLimit")], [(confirmed, round(cap * NS))])
        # 8 W charger minus 0.2 W hotel load and 0.15 W planned radio demand.
        duration = min((55 - battery(confirmed)) / 7.65, cap)
        [(start, selected)] = run.vector(app, "selectedChargeDuration")
        check(start, confirmed)
        check(abs(selected - duration) < 1e-7, True)
        check(supply, [(0, 0), (confirmed, 8), (confirmed + round(selected * NS), 0)])
    admitted = run.case != "DockShort"
    margin = available[-1][1] - required[-1][1]
    check(margin >= 0, admitted)
    # CooperativeDockingVehicleApp enters COMPLETE after clearance, then decides on the route.
    berth = [] if direct else [1, 2, 3, 4, 5, 6, 9, 7]
    check(run.values(app, "dockState"), berth + ([10, 11, 12] if admitted else [13]))
    finish = run.vector(app, "dockState")[-1][0] if admitted else None
    if admitted:
        check(battery(finish) >= 8, True)
    return dict(admissionMarginJ=margin, completedNs=finish, generatedJ=integrate(supply, HORIZON),
                consumedJ=integrate(demand, HORIZON), finalJ=battery(HORIZON),
                returnJ=battery(finish) if admitted else None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True)
    results = {}
    for case in CAPS:
        trial = output / case
        trial.mkdir()
        command = ["ardora", "--" + args.mode, "-u", "Cmdenv", "-f", "dock.ini", "-c", case, "-r", "0",
                   "--result-dir=" + str(trial)]
        with (trial / "run.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
        check("Simulation time limit reached -- at t=40s," in (trial / "run.log").read_text(), True)
        results[case] = verify(Run(trial, case))
        print(case, results[case], flush=True)
    (output / "results.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
