"""Reproduce the fixed links, optionally comparing one archived VHF path."""
import argparse
import csv
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

import numpy as np
from Py1812 import P1812

from paths import coastal_zones, generate, transect


def check_synthetic():
    # The two median losses alone do not detect a misclassified ridge.
    heights = np.array([0, 0, 99.9, 100, 100.1, 150])
    sea = np.array([True, False, False, False, False, False])
    np.testing.assert_array_equal(coastal_zones(heights, sea), [1, 3, 3, 3, 4, 4])
    _, _, headland = transect(150)
    np.testing.assert_array_equal(headland[45:56], [1, 3, 3, 3, 4, 4, 4, 3, 3, 3, 1])
    if generate() != Path(__file__).with_name("paths.inc").read_text():
        raise ValueError("Fixed-link predictions differ from paths.inc")
    print("Zone boundaries and both fixed-link predictions passed")


def verify_digest(path, expected):
    if sha256(path.read_bytes()).hexdigest() != expected:
        raise ValueError(f"Unexpected SHA-256 for {path}")


def measurement(archive):
    verify_digest(archive, "86f6067fa81a59bb036f493cd17c5cf15189a242236cb91efba3d0f2400bb05d")
    with ZipFile(archive) as bank:
        entries = bank.read("disk2/bands1_3/BANDII.TIM").splitlines()
    line, = [entry for entry in entries if entry.startswith(b"200534|")]
    row = [value.strip() for value in line.decode("ascii").split("|")]
    if (row[1], row[13], row[9], row[29]) != ("Kippure", "Dalton", "V", "F"):
        raise ValueError("Unexpected path, polarization or measurement type")
    # Annex 1, Table VI-1 proposed layout. The record number occupies column 0.
    measured = {p: float(row[i]) for p, i in [(1, 42), (10, 45), (50, 46)]}
    np.testing.assert_array_equal(list(measured.values()), [39, 21, 19])
    return float(row[11]) / 1000, float(row[8]), float(row[18]), measured


def compare(archive):
    frequency, tx_height, rx_height, measured = measurement(archive)
    source = Path(P1812.__file__).resolve()
    verify_digest(source, "de5de35d2cda26677e654f92ab13183f9f9f40b06bb57a2fa46070efeea4ec2e")
    profile = source.parents[2] / "tests/validation_profiles/b2iseac.csv"
    verify_digest(profile, "64ac8800d4417152de2f8458564923f3f69bb57d52590e76858079f7f3b67cd8")
    with profile.open(newline="") as stream:
        rows = csv.reader(stream)
        next(rows)  # Profile ID
        tx_lat, tx_lon, rx_lat, rx_lon = [float(next(rows)[1]) for _ in range(4)]
        for row in rows:
            if row == ["{Begin of Profile}"]:
                break
        count = int(next(rows)[1])
        d, h, _, clutter, zone = np.array([next(rows) for _ in range(count)], dtype=float).T
    # Retain the supplied shoreline even for zero-elevation land samples.
    sea = zone == 1
    zones = coastal_zones(h, sea)
    first, last = np.flatnonzero(sea)[[0, -1]]
    dct = (d[first - 1] + d[first]) / 2
    dcr = d[-1] - (d[last] + d[last + 1]) / 2
    print("Time(%)  Observed(dBµV/m)  Predicted(dBµV/m)  Prediction minus observation(dB)")
    # These are regression values for this geometry, not accuracy thresholds.
    baseline = {1: 49.719, 10: 39.968, 50: 18.143}
    for p, observed in measured.items():
        _, predicted = P1812.bt_loss(frequency, p, d, h, clutter, zones, tx_height,
                                     rx_height, 2, tx_lat, rx_lat, tx_lon, rx_lon,
                                     Ptx=1, pL=50, dct=dct, dcr=dcr)
        np.testing.assert_allclose(predicted, baseline[p], rtol=0, atol=0.0005)
        print(f"{p:7d}  {observed:16.1f}  {predicted:17.3f}  {predicted - observed:+.3f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, help="Local ITU-R VHF/UHF databank ZIP")
    args = parser.parse_args()
    check_synthetic()
    if args.archive:
        compare(args.archive)
