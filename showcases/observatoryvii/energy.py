# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the same scarce season across individual power interventions."""
import concurrent.futures
import csv
from pathlib import Path
import sys
import analyze
import run


def main():
    root = Path(sys.argv[1]).resolve()
    # Use the frozen annual executable. Include the full lean period and recovery.
    folder = root/"energy"
    folder.mkdir()
    (folder/"campaign").symlink_to(root/"campaign")
    cases = [(900, p, 180, 32, 64, name) for p, names in (
        (1, ("control", "unserved", "poor")),
        (9, ("control", "unserved", "poor", "fixed", "reactive", "forecast", "horizon", "neutral"))
    ) for name in names]
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        rows = [r for r, _ in pool.map(lambda case: run.simulate(case, folder), cases)]
    if not int(rows[0]["visits"]) or int(rows[1]["visits"]) or rows[0]["harvestJ"] != rows[1]["harvestJ"]:
        raise ValueError("maintenance intervention did not run")
    if len({r["events"] for r in rows}) != 1:
        raise ValueError("unmatched forcing")
    for row in rows:
        analyze.verify_totals(row)
    with (folder/"energy.csv").open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
