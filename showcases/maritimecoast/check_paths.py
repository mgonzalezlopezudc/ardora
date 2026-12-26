"""Reproduce fixed and moving profiles and optionally compare an archived VHF path."""
import argparse
import csv
import math
from hashlib import sha256
from pathlib import Path
import xml.etree.ElementTree as ET
from zipfile import ZipFile

import numpy as np
from Py1812 import P1812

from paths import coastal_zones, generate, transect
from tracks import crossing, generate_track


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


def check_tracks():
    # Compare interpolation with new path predictions between the stored nodes.
    for name, height in (("open", 0), ("ridge", 150)):
        path = Path(__file__).with_name(f"track-{name}.xml")
        if generate_track(height) != path.read_text():
            raise ValueError(f"Predictions differ from {path}")
        samples = ET.parse(path).getroot()
        x = np.array([float(row.get("x")) for row in samples])
        np.testing.assert_array_equal(x[[0, -1]], [-800, 800])
        if not np.all(np.diff(x) > 0):
            raise ValueError("Unordered track")
        probes = np.concatenate([x[:-1] + f * np.diff(x) for f in (.25, .5, .75)])
        for key, hz in (("lowDb", 161975000), ("highDb", 162025000)):
            db = [float(row.get(key)) for row in samples]
            reference = [crossing(pos, height, hz) for pos in probes]
            errors = np.abs(np.interp(probes, x, db) - reference)
            print(f"{name}, {hz} Hz, {len(probes)} probes, max difference {errors.max():.6f} dB")
            np.testing.assert_allclose(errors, 0, atol=.03, rtol=0)


def check_crossing(path):
    # Recompute each path directly at the transmission position, without
    # looking up any XML samples. TrackTwoRay has no P.1812 profile.
    with path.open(newline="") as stream:
        runs = list(csv.DictReader(stream))
    for name, height, threshold in (("TrackOpen", 0, -80), ("TrackRidge", 150, -80), ("TrackSensitive", 150, -90)):
        rows = [row for row in runs if row["config"] == name]
        if len(rows) != 26 or len({row["tx_s"] for row in rows}) != 26:
            raise ValueError(f"{name} requires 26 distinct transmissions")
        errors = []
        for row in rows:
            hz = {"1": 161975000, "2": 162025000}[row["ais_channel"]]
            loss = crossing(-800 + 5 * float(row["tx_s"]), height, hz)
            errors.append(abs(loss - float(row["profile_loss_db"])))
            if int(row["decoded"]) != (10 * math.log10(12500) - loss >= threshold):
                raise ValueError(f"{name} direct prediction disagrees at {row['tx_s']} s")
        np.testing.assert_allclose(errors, 0, atol=.03, rtol=0)
        print(f"{name}, 26 matching decisions, max difference {max(errors):.6f} dB")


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
    parser.add_argument("--crossing", type=Path, help="crossing.csv from harbour_services.py")
    args = parser.parse_args()
    check_synthetic()
    check_tracks()
    if args.crossing:
        check_crossing(args.crossing)
    if args.archive:
        compare(args.archive)
