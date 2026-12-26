#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare San Francisco water levels with predictions, then replay five samples over AIS."""
import argparse
import csv
from datetime import datetime, timedelta, timezone
from decimal import Decimal, ROUND_HALF_UP
import hashlib
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/maritime"))
from harbour_services import expected, received_bits, require, simulate

START = datetime(2023, 7, 1, tzinfo=timezone.utc)


def load(path, digest):
    require(hashlib.sha256(path.read_bytes()).hexdigest() == digest, f"Unexpected NOAA file {path}")
    with path.open(newline="") as stream:
        rows = list(csv.reader(stream))[1:]
    require(len(rows) == 240, "Expected 24 hours at six-minute intervals")
    for index, row in enumerate(rows):
        timestamp = START + timedelta(minutes=6 * index)
        require(row[0] == timestamp.strftime("%Y-%m-%d %H:%M"), f"Unexpected time {row[0]}")
    return rows


def replay(folder, mode, levels):
    reports = folder / "reports.xml"
    events = [f'<weather at="{360*i + 90}s" sample="{360*i}s" lat="37.806305" lon="-122.46589" levelCm="{cm}"/>'
              for i, cm in enumerate(levels)]
    reports.write_text("<reports>" + "".join(events) + "</reports>")
    epoch = int(START.timestamp())
    data = simulate(folder, mode, "vdes/coruna", "HarbourReports", "harbour.ini", 1560,
                    f'--*.shore.aisApp.schedule=xmldoc("{reports}")',
                    f'--*.*.aisApp.epochSeconds={epoch}', f'--*.*.utcEpochSeconds={epoch}',
                    '--*.chart.epoch="2023-07-01T00:00:00Z"')
    expected(data, "ship.aisApp", weatherAccepted=5, weatherStale=0, lastWaterLevelCm=levels[-1])
    messages = [b for b in received_bits(folder / "HarbourReports/received.nmea") if b[:6] == "001000"]
    require(len(messages) == 5, "Expected five FI 31 observations")
    for index, (bits, cm) in enumerate(zip(messages, levels)):
        require(len(bits) == 360 and int(bits[40:50], 2) == 1 and int(bits[50:56], 2) == 31,
                "Unexpected application identifier")
        # FI 31 uses signed thousandths of a minute, or 60,000 units per degree.
        require(int(bits[56:81], 2) == 2**25 - 7347953 and int(bits[81:105], 2) == 2268378,
                "Wrong station position")
        require(int(bits[106:111], 2) == 1 and int(bits[111:116], 2) == 0 and
                int(bits[116:122], 2) == index * 6, "Wrong UTC measurement minute")
        require(int(bits[201:213], 2) - 1000 == cm, "Wrong water level")
    print("Received five FI 31 reports (cm):", *levels)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observations", type=Path)
    parser.add_argument("predictions", type=Path)
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    measured = load(args.observations, "6c23734af4152b9f1b7cd327665acb8c8844e3bf7226de27530cf28c447f85fa")
    predicted = load(args.predictions, "9b730b1adc2f4be0522fd78233eda1aa72173c3635258b01a0675c9347ccc7b7")
    require(all(row[4:] == ["0", "0", "0", "v"] for row in measured), "Expected verified levels")
    # NOAA marks inferred values with I=1. Use only original observations.
    errors = [Decimal(a[1]) - Decimal(b[1]) for a, b in zip(measured, predicted) if a[3] == "0"]
    require(len(errors) == 239 and all(row[3] == "0" for row in measured[:5]), "Unexpected inferred record")
    print(f"{len(errors)} observed minus predicted (m): mean {sum(errors)/len(errors):+.5f}, "
          f"MAE {sum(map(abs, errors))/len(errors):.5f}, max absolute {max(map(abs, errors))}")
    levels = [int((100 * Decimal(row[1])).to_integral_value(rounding=ROUND_HALF_UP)) for row in measured[:5]]
    with tempfile.TemporaryDirectory(prefix="ardora-tide-") as work:
        replay(Path(work), args.mode, levels)


if __name__ == "__main__":
    main()
