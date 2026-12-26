"""Build small synthetic subsets and verify conversion, delay and rejected inputs."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET

import h5py
import numpy as np

from hydro import convert


def fixture(path, edition, feature, fields, values):
    with h5py.File(path, "w") as data:
        data.attrs.update(productSpecification="INT.IHO.S-" + edition, horizontalCRS=4326,
                          verticalDatumReference=1, verticalDatum=23)
        coverage = data.create_group(feature)
        coverage.attrs["dataCodingFormat"] = 2
        instance = coverage.create_group(feature + ".01")
        instance.attrs.update(gridOriginLongitude=-8.386, gridOriginLatitude=43.368,
                              gridSpacingLongitudinal=.001, gridSpacingLatitudinal=.001)
        for i, row in enumerate(values):
            g = instance.create_group(f"Group.{i+1:03}")
            g.attrs["timePoint"] = f"20260614T080{i}00Z"
            samples = np.zeros((3, 3), dtype=[(field, "f4") for field in fields])
            samples[:] = row
            g["values"] = samples


def check():
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        paths = [folder / f"{n}.h5" for n in (102, 104, 111)]
        fixture(paths[0], "102.3.0.0", "BathymetryCoverage", ["depth"], [(7.5,)])
        fixture(paths[1], "104.2.0", "WaterLevel", ["waterLevelHeight"], [(0,), (-.35,), (.25,)])
        fixture(paths[2], "111.2.0", "SurfaceCurrent", ["surfaceCurrentSpeed", "surfaceCurrentDirection"],
                [(1, 90), (1, 270), (0, 0)])
        def run(delay):
            return convert(paths, folder, -8.385, 43.369, 25, delay)
        if run(0) != 1781424000:
            raise ValueError("Unexpected UTC epoch")
        if (folder / "hydro.xml").read_bytes() != Path(__file__).with_name("hydro.xml").read_bytes():
            raise ValueError("Example schedule differs from the imported grids")
        with (folder / "reference.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        if [r["off_position"] for r in rows] != ["0", "1", "0"] or abs(float(rows[1]["water_column_m"]) - 7.15) > 1e-6:
            raise ValueError("Drift or vertical reference changed")
        run(120)
        if (folder / "hydro.xml").read_bytes() != Path(__file__).with_name("hydro-delayed.xml").read_bytes():
            raise ValueError("Delayed schedule differs from the imported grids")
        if ET.parse(folder / "hydro.xml").find("weather").attrib != dict(
                sample="0s", lat="43.369", lon="-8.385", levelCm="0", at="210s"):
            raise ValueError("Delay must preserve measurement time")
        for path, key, value in [(paths[1], "verticalDatum", 2), (paths[0], "horizontalCRS", 3395)]:
            with h5py.File(path, "r+") as data:
                original = data.attrs[key]
                data.attrs[key] = value
            try:
                run(0)
            except ValueError:
                pass
            else:
                raise ValueError(f"Mismatched {key} accepted")
            with h5py.File(path, "r+") as data:
                data.attrs[key] = original
        print("Hydrography conversion and rejection checks passed")


if __name__ == "__main__":
    check()
