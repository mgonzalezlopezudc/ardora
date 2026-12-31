"""Build small synthetic subsets and verify conversion, delay and rejected inputs."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET

import h5py
import numpy as np

from hydro import convert


# The fixed station is at [1, 2]. The first current carries the aid to
# [1, 3], the only point where the second current will return it.
STATION = (1, 2)


def fixture(path, edition, feature, fields, values):
    with h5py.File(path, "w") as data:
        data.attrs.update(productSpecification="INT.IHO.S-" + edition, horizontalCRS=4326,
                          verticalDatumReference=1, verticalDatum=23)
        if feature != "SurfaceCurrent":
            data.attrs["verticalCS"] = 6498 if feature == "BathymetryCoverage" else 6499
        coverage = data.create_group(feature)
        coverage.attrs["dataCodingFormat"] = 2
        coverage.attrs["dataOffsetCode"] = 5 if feature == "BathymetryCoverage" else 1
        coverage.attrs["sequencingRule.scanDirection"] = "longitude,latitude"
        instance = coverage.create_group(feature + ".01")
        instance.attrs.update(gridOriginLongitude=-8.386, gridOriginLatitude=43.368,
                              gridSpacingLongitudinal=.0005, gridSpacingLatitudinal=.001,
                              startSequence="0,0", numPointsLongitudinal=5, numPointsLatitudinal=3)
        for i, row in enumerate(values):
            g = instance.create_group(f"Group_{i+1:03}")
            if feature != "BathymetryCoverage":
                g.attrs["timePoint"] = f"20260614T080{i}00Z"
            samples = np.zeros((3, 5), dtype=[(field, "f4") for field in fields])
            samples[(1, 3) if feature == "SurfaceCurrent" and i == 1 else STATION] = row
            g["values"] = samples


def check():
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        paths = [folder / f"{n}.h5" for n in (102, 104, 111)]
        fixture(paths[0], "102.3.0.0", "BathymetryCoverage", ["depth"], [(7.5,)])
        fixture(paths[1], "104.2.0", "WaterLevel", ["waterLevelHeight"], [(0,), (-.35,), (.25,)])
        fixture(paths[2], "111.2.0", "SurfaceCurrent", ["surfaceCurrentSpeed", "surfaceCurrentDirection"],
                [(1, 90), (1, 270), (0, 0)])

        def run(delay=0):
            return convert(paths, folder, -8.385, 43.369, 25, delay)

        def reject(message):
            try:
                run()
            except ValueError as error:
                if message not in str(error):
                    raise
            else:
                raise ValueError(f"Expected rejection for {message}")

        def compare_schedule(filename):
            if (folder / "hydro.xml").read_bytes() != Path(__file__).with_name(filename).read_bytes():
                raise ValueError(f"Imported schedule differs from {filename}")

        def reference():
            with (folder / "reference.csv").open() as stream:
                return list(csv.DictReader(stream))

        if run() != 1781424000:
            raise ValueError("Unexpected UTC epoch")
        compare_schedule("hydro.xml")
        rows = reference()
        if [r["off_position"] for r in rows] != ["0", "1", "0"] or abs(float(rows[1]["water_column_m"]) - 7.15) > 1e-6:
            raise ValueError("Drift or vertical reference changed")
        run(120)
        compare_schedule("hydro-delayed.xml")
        if ET.parse(folder / "hydro.xml").find("weather").attrib != dict(
                sample="0s", lat="43.369", lon="-8.385", levelCm="0", at="210s"):
            raise ValueError("Delay must preserve measurement time")

        # A downward axis reverses the encoded sign at both nonzero epochs.
        fixture(paths[1], "104.2.0", "WaterLevel", ["waterLevelHeight"], [(0,), (.35,), (-.25,)])
        with h5py.File(paths[1], "r+") as data:
            data.attrs["verticalCS"] = 6498
        run()
        compare_schedule("hydro.xml")
        if [float(row["water_column_m"]) for row in reference()] != [float(row["water_column_m"]) for row in rows]:
            raise ValueError("Changing vertical axis changed water column")

        for index, group, key, value, message in [
            (1, "/", "verticalDatum", 2, "common vertical datum"),
            (0, "/", "horizontalCRS", 3395, "EPSG:4326"),
            (0, "/", "verticalCS", 6499, "positive down"),
            (1, "/", "verticalCS", 0, "verticalCS"),
            (1, "/", "verticalCS", None, "verticalCS"),
            (2, "SurfaceCurrent/SurfaceCurrent.01", "startSequence", "0,2", "startSequence"),
            (2, "SurfaceCurrent", "sequencingRule.scanDirection", "latitude,longitude", "longitude-first"),
            (0, "BathymetryCoverage", "dataOffsetCode", 1, "dataOffsetCode"),
            (1, "WaterLevel", "dataOffsetCode", 5, "dataOffsetCode"),
            (2, "SurfaceCurrent", "dataOffsetCode", 5, "dataOffsetCode"),
            (0, "BathymetryCoverage/BathymetryCoverage.01", "numPointsLatitudinal", 5, "row per latitude"),
        ]:
            with h5py.File(paths[index], "r+") as data:
                attrs = data[group].attrs
                original = attrs[key]
                if value is None:
                    del attrs[key]
                else:
                    attrs[key] = value
            reject(message)
            with h5py.File(paths[index], "r+") as data:
                data[group].attrs[key] = original

        # Fields in every timestamp must be validated even if its cell is never read.
        with h5py.File(paths[2], "r+") as data:
            group = data["SurfaceCurrent/SurfaceCurrent.01/Group_003"]
            del group["values"]
            group["values"] = np.zeros((3, 5), dtype=[("surfaceCurrentSpeed", "f4")])
        reject("Missing coverage field")
        fixture(paths[2], "111.2.0", "SurfaceCurrent", ["surfaceCurrentSpeed", "surfaceCurrentDirection"],
                [(1, 90), (1, 270), (0, 0)])

        # The original synthetic inputs used dotted group names.
        for path, feature in zip(paths, ("BathymetryCoverage", "WaterLevel", "SurfaceCurrent"), strict=True):
            with h5py.File(path, "r+") as data:
                instance = data[f"{feature}/{feature}.01"]
                for key in list(instance):
                    instance.move(key, key.replace("_", "."))
        run()
        compare_schedule("hydro.xml")

        for depth in (-14, 9999, 11050, -14.1, 11050.1, 1000000, np.nan):
            fixture(paths[0], "102.3.0.0", "BathymetryCoverage", ["depth"], [(depth,)])
            if depth in (-14, 9999, 11050):
                run()
                if float(reference()[0]["depth_m"]) != depth:
                    raise ValueError(f"Lost depth {depth}")
            else:
                reject("No bathymetry")
        print("Hydrography conversion and rejection checks passed")


if __name__ == "__main__":
    check()
