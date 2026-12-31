"""Convert aligned IHO regular grids into AIS reports for one site and a drifting aid."""
import argparse
import csv
from contextlib import ExitStack, contextmanager
from datetime import datetime, timezone
import math
import re
from pathlib import Path
import xml.etree.ElementTree as ET

import h5py


PRODUCTS = {
    "BathymetryCoverage": ("102.3.0", ("depth",)),
    "WaterLevel": ("104.2.0", ("waterLevelHeight",)),
    "SurfaceCurrent": ("111.2.0", ("surfaceCurrentSpeed", "surfaceCurrentDirection")),
}
GRID = ("gridOriginLongitude", "gridOriginLatitude", "gridSpacingLongitudinal", "gridSpacingLatitudinal")


def text(value):
    return value.decode("ascii") if isinstance(value, bytes) else str(value)


@contextmanager
def read_grid(filename, feature):
    """Validate every group and keep its datasets open for individual cell reads."""
    edition, fields = PRODUCTS[feature]
    with h5py.File(filename) as data:
        product = text(data.attrs["productSpecification"])
        prefix = "INT.IHO.S-" + edition
        if product not in (prefix, prefix + ".0") or int(data.attrs["horizontalCRS"]) != 4326:
            raise ValueError(f"{filename} requires {prefix} in EPSG:4326")
        container = data[feature]
        if int(container.attrs["dataCodingFormat"]) != 2:
            raise ValueError("Only regular grids (DCF 2) are supported")
        instances = [g for key, g in container.items() if key.startswith(feature + ".")]
        if len(instances) != 1:
            raise ValueError("Select exactly one coverage instance")
        instance = instances[0]
        # S-102 centres cells on the origin grid point. For S-104 and
        # S-111 this converter samples the default lower-left vertices.
        expected_offset = 5 if feature == "BathymetryCoverage" else 1
        if container.attrs.get("dataOffsetCode", expected_offset) != expected_offset:
            raise ValueError(f"Unsupported dataOffsetCode for {feature}")
        if text(instance.attrs.get("startSequence", "0,0")).replace(" ", "") != "0,0":
            raise ValueError("Only a lower-left startSequence of 0,0 is supported")
        scan = text(container.attrs.get("sequencingRule.scanDirection", "longitude,latitude"))
        if (container.attrs.get("sequencingRule.type", 1) != 1
                or scan.lower().replace(" ", "") not in ("longitude,latitude", "x,y")):
            raise ValueError("Expected linear, longitude-first grid storage")
        grid = tuple(float(instance.attrs[k]) for k in GRID)
        if not all(map(math.isfinite, grid)) or min(grid[2:]) <= 0:
            raise ValueError("Grid axes must increase east and north")
        datum = None
        if feature != "SurfaceCurrent":
            def attribute(key):
                return int(instance.attrs[key] if key in instance.attrs else data.attrs[key])
            datum = (attribute("verticalDatumReference"), attribute("verticalDatum"))
            if min(datum) <= 0:
                raise ValueError("Unknown chart datum")
        if feature == "BathymetryCoverage" and data.attrs.get("verticalCS", 6498) != 6498:
            raise ValueError("S-102 depth must be positive down")
        if feature == "WaterLevel" and data.attrs.get("verticalCS") not in (6498, 6499):
            raise ValueError("S-104 requires verticalCS 6498 (down) or 6499 (up)")
        samples = {}
        shape = None
        for key, group in instance.items():
            if not re.fullmatch(r"Group[_.][0-9]+", key):
                continue
            stamp = None
            if feature != "BathymetryCoverage":
                stamp = datetime.strptime(text(group.attrs["timePoint"]), "%Y%m%dT%H%M%SZ").replace(tzinfo=timezone.utc)
            values = group["values"]
            if stamp in samples or values.ndim != 2 or (shape is not None and values.shape != shape):
                raise ValueError("Expected distinct times and a consistent two-dimensional grid")
            shape = values.shape
            if (instance.attrs.get("numPointsLatitudinal", shape[0]) != shape[0]
                    or instance.attrs.get("numPointsLongitudinal", shape[1]) != shape[1]):
                raise ValueError("Expected one array row per latitude and one column per longitude")
            if not all(field in (values.dtype.names or ()) for field in fields):
                raise ValueError("Missing coverage field")
            samples[stamp] = values
        if not samples:
            raise ValueError("No coverage groups")
        yield (grid, shape), datum, samples


def convert(paths, output, lon, lat, radius_m, delay_s):
    with ExitStack() as stack:
        grids = [stack.enter_context(read_grid(path, feature)) for path, feature in zip(paths, PRODUCTS, strict=True)]
        return _convert_open_grids(*grids, output, lon, lat, radius_m, delay_s)


def _convert_open_grids(depth, water, flow, output, lon, lat, radius_m, delay_s):
    if not depth[0] == water[0] == flow[0] or depth[1] != water[1]:
        raise ValueError("Coincident grids and a common vertical datum are required")
    if water[2].keys() != flow[2].keys():
        raise ValueError("Water levels and surface currents must have matching UTC timestamps")
    if not (math.isfinite(radius_m) and radius_m > 0 and math.isfinite(delay_s) and delay_s >= 0):
        raise ValueError("Invalid watch radius or delivery delay")
    ((x0, y0, dx, dy), (ny, nx)) = depth[0]

    def cell(x, y):
        col, row = round((x - x0) / dx), round((y - y0) / dy)
        if not (0 <= col < nx and 0 <= row < ny and -90 < y < 90 and -180 <= x <= 180):
            raise ValueError("Aid or station outside the coverage")
        return row, col

    times = sorted(water[2])
    if len({t.replace(second=0) for t in times}) != len(times):
        raise ValueError("FI 31 needs distinct measurement minutes")
    positive_down = water[2][times[0]].file.attrs["verticalCS"] == 6498
    site = cell(lon, lat)
    bottom = float(depth[2][None][site]["depth"])
    if not -14 <= bottom <= 11050:  # S-102 Table 10-3, closed interval
        raise ValueError("No bathymetry at the station")
    east = north = 0.0
    events, reference = [], []
    for index, stamp in enumerate(times):
        # Local tangent plane for a small exercise area. Integrate the previous
        # cell velocity up to this sample, without using future observations.
        seconds = (stamp - times[0]).total_seconds()
        if index:
            dt = (stamp - times[index - 1]).total_seconds()
            east += u * dt
            north += v * dt
        x = lon + math.degrees(east / (6371000 * math.cos(math.radians(lat))))
        y = lat + math.degrees(north / 6371000)
        location = cell(x, y)
        current = flow[2][stamp][location]
        speed, bearing = (float(current[field]) for field in PRODUCTS["SurfaceCurrent"][1])
        height = water[2][stamp][site]["waterLevelHeight"]
        # Normalize the downward vertical axis to positive up.
        level = float(-height if positive_down else height)
        if not (0 <= speed < 99 and 0 <= bearing <= 360 and -10 <= level <= 30):
            raise ValueError("Unavailable or out-of-profile water level or current")
        u = speed * 1852 / 3600 * math.sin(math.radians(bearing))
        v = speed * 1852 / 3600 * math.cos(math.radians(bearing))
        off = int(math.hypot(east, north) > radius_m)
        reference.append((seconds, x, y, off, bottom, level, bottom + level))
        events.append((90 + seconds + delay_s, ET.Element("weather", sample=f"{seconds:g}s",
                       lat=str(lat), lon=str(lon), levelCm=str(round(level * 100)))))
        events.append((100 + seconds, ET.Element("aid", mmsi="992240011", type="24", name="ENTRANCE",
                       virtual="0", lat=str(y), lon=str(x), off=str(off))))
    reports = ET.Element("reports")
    for at, event in sorted(events, key=lambda e: e[0]):
        event.set("at", f"{at:g}s")
        reports.append(event)
    output.mkdir(parents=True, exist_ok=True)
    ET.indent(reports)
    ET.ElementTree(reports).write(output / "hydro.xml", encoding="utf-8")
    with (output / "reference.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["sample_s", "aid_lon", "aid_lat", "off_position", "depth_m", "level_m", "water_column_m"])
        writer.writerows(reference)
    return int(times[0].timestamp())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("grids", nargs=3, type=Path, help="S-102, S-104 and S-111 HDF5 files, in that order")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--lon", type=float, required=True)
    parser.add_argument("--lat", type=float, required=True)
    parser.add_argument("--radius-m", type=float, default=25)
    parser.add_argument("--delay-s", type=float, default=0)
    args = parser.parse_args()
    print("epochSeconds =", convert(args.grids, args.out, args.lon, args.lat, args.radius_m, args.delay_s))
