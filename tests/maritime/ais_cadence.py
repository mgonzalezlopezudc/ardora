"""Compare AIS shore reception intervals with the pinned INFORE archive."""

import argparse
from collections import defaultdict
import csv
from datetime import datetime
import io
from itertools import pairwise
import json
from pathlib import Path
from statistics import median
import sys
import zipfile

from maritime import HERE, ROOT, Suite, require
from research import digest, environment

sys.path.insert(0, str(ROOT))
from showcases.ais.analysis import measurements

ARCHIVE_SHA256 = "254ac002296de593b24aaf269eae268f3df7215f8f88ed94046c5be6e0f10492"
# Inclusive bounds in knots, simulation speed in m/s, nominal interval in seconds.
BANDS = [(6, 12, 5, 10), (16, 21, 10, 6), (25, 35, 15, 2)]


def motion(row):
    if not all(row[key] for key in ("shiptype", "speed", "course")):
        return None
    kind, speed, course = int(row["shiptype"]), float(row["speed"]), float(row["course"])
    if 60 <= kind <= 89 and 0 <= course < 360:
        for low, high, _, nominal in BANDS:
            if low <= speed <= high:
                # Match the AIS tenths used by both sources at the cutoffs.
                return nominal, kind, round(10 * speed), round(10 * course)
    return None


def field_groups(rows):
    tracks = defaultdict(list)
    for row in rows:
        require(row["shipid"], "missing ship identifier")
        instant = int(datetime.fromisoformat(row["t"]).timestamp())
        tracks[row["shipid"]].append((instant, motion(row)))

    groups = defaultdict(list)
    for track in tracks.values():
        # Stable ordering keeps archive order for ties. Never bridge excluded rows.
        track.sort(key=lambda point: point[0])
        by_band = defaultdict(list)
        for (start, a), (end, b) in pairwise(track):
            if a and b and a[:2] == b[:2] and abs(a[2] - b[2]) <= 10:
                delta = abs(a[3] - b[3])
                if min(delta, 3600 - delta) <= 30:
                    by_band[a[0]].append(end - start)
        for nominal, gaps in by_band.items():
            groups[nominal].append(gaps)
    return dict(rows=sum(map(len, tracks.values())), ships=len(tracks)), groups


def read_archive(path):
    require(digest(path) == ARCHIVE_SHA256, "unexpected INFORE archive SHA-256")
    with zipfile.ZipFile(path) as archive, archive.open("INFORE_AIS_dataset/ais.csv") as data:
        return field_groups(csv.DictReader(io.TextIOWrapper(data, encoding="utf-8")))


def summarize(groups, nominal):
    retained = [gaps for gaps in groups if len(gaps) >= 10]
    require(retained, f"no qualifying series for {nominal}s")
    medians = [median(gaps) for gaps in retained]

    def typical_share(predicate):
        return median(sum(map(predicate, gaps)) / len(gaps) for gaps in retained)

    return dict(eligible_intervals=sum(map(len, groups)), series=len(retained),
                intervals=sum(map(len, retained)), ties=sum(gaps.count(0) for gaps in retained),
                long_intervals=sum(gap > 1.5 * nominal for gaps in retained for gap in gaps),
                median_s=median(medians), range_s=[min(medians), max(medians)],
                within_one_s=typical_share(lambda gap: abs(gap - nominal) <= 1),
                long_gap=typical_share(lambda gap: gap > 1.5 * nominal))


def simulated_gaps(results, speed, nominal):
    run = measurements.read_run(results.path.parent / "observations.csv")
    ticks = 10 ** -run.scale
    require(run.id == results.run_id and run.start == 0 and run.end == 721 * ticks and run.record_arrivals,
            f"{results.path}: wrong run or measurement window")
    stations = run.records["STATION"]
    require(len(stations) == 2 and sorted((s.profile, s.source, s.receiver) for s in stations)
            == [("classA", 1, 0), ("shore", 0, 1)], "expected Class A to shore")
    ship = next(s for s in stations if s.source)
    shore = next(s for s in stations if s.receiver)
    transmissions, deliveries = measurements.associate(run)
    results.check("ship[0].radio.transmitter", "rfTransmissions:count", len(transmissions))
    times = []
    for delivery in deliveries.values():
        # A straight line in scene coordinates changes geographic bearing slightly.
        require(delivery.station == shore.station and delivery.mmsi == ship.mmsi
                and delivery.message in (1, 2, 3) and delivery.speed == round(speed * 36000 / 1852)
                and delivery.course is not None and abs(delivery.course - 900) <= 2,
                f"{results.path}: unexpected source, receiver or motion")
        if 120 * ticks <= delivery.time < 720 * ticks:
            times.append(delivery.time // ticks)
    times.sort()
    require(len(times) >= 11 and times[0] <= 120 + nominal and times[-1] >= 720 - nominal - 1,
            f"{results.path}: position deliveries do not span the measurement window")
    gaps = [b - a for a, b in pairwise(times)]
    require(median(gaps) == nominal, f"{results.path}: unexpected simulated cadence")
    return gaps


def compare(archive, output, mode):
    counts, field = read_archive(archive)
    output.mkdir()
    provenance = environment(mode)
    provenance["archive_sha256"] = ARCHIVE_SHA256
    (output / "environment.json").write_text(json.dumps(provenance, indent=2))
    suite = Suite(output, mode)
    bands = []
    for low, high, speed, nominal in BANDS:
        runs = []
        for seed in range(3):
            results = suite.run(HERE, "ShoreCadence", f"{speed}mps-{seed}", seed=seed,
                                overrides=("-f", "ais-cadence.ini", f"--*.ship[0].mobility.speed={speed}mps"))
            require(suite.measurements[-1]["simulation_s"] == 721, "wrong simulation time limit")
            runs.append(simulated_gaps(results, speed, nominal))
        bands.append(dict(knots=[low, high], speed_mps=speed, nominal_s=nominal,
                          field=summarize(field[nominal], nominal), simulation=summarize(runs, nominal)))
    for key in ("binary", "inet_binary"):
        require(digest(Path(provenance[key])) == provenance[key + "_sha256"],
                f"{provenance[key]} changed during experiment")
    return dict(archive=counts, bands=bands)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path, help="new directory for the nine runs and comparison")
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    report = compare(args.archive, args.output.resolve(), args.mode)
    (args.output / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
