# SPDX-License-Identifier: LGPL-3.0-or-later
"""Prepare fixed-station Celsius traces from a small CF-1.11 NetCDF-3 field."""

import argparse
import csv
from datetime import datetime
import hashlib
from itertools import product
import json
import math
from pathlib import Path

import numpy as np
from scipy.io import netcdf_file


def read_values(variable):
    """Apply validity metadata in the file's units before axis normalization."""
    values = variable[:].astype(float)
    for key in ("_FillValue", "missing_value"):
        if hasattr(variable, key):
            values[np.isin(values, getattr(variable, key))] = np.nan
    if hasattr(variable, "valid_range"):
        if hasattr(variable, "valid_min") or hasattr(variable, "valid_max"):
            raise ValueError("Conflicting validity bounds")
        bounds = np.asarray(variable.valid_range, dtype=float)
    else:
        bounds = np.asarray([getattr(variable, "valid_min", -math.inf),
                             getattr(variable, "valid_max", math.inf)], dtype=float)
    if bounds.shape != (2,) or not bounds[0] <= bounds[1]:
        raise ValueError("Expected ordered lower and upper bounds")
    values[(values < bounds[0]) | (values > bounds[1])] = np.nan
    return values


def read_grid(path):
    """Return axes in seconds, depth (positive down), north and east metres."""
    with netcdf_file(path, mmap=False) as ds:
        if ds.Conventions != b"CF-1.11":
            raise ValueError("Expected the CF-1.11 local-grid profile")
        data = ds.variables["temperature"]
        if (data.dimensions != ("time", "depth", "y", "x") or data.units != b"degree_Celsius"
                or data.standard_name != b"sea_water_temperature"):
            raise ValueError("Expected sea_water_temperature(time,depth,y,x) in Celsius")
        values = read_values(data)
        axes = []
        for index, name in enumerate(data.dimensions):
            coord = ds.variables[name]
            if coord.dimensions != (name,):
                raise ValueError("Expected one-dimensional coordinates")
            if name == "time":
                if coord.calendar != b"standard" or not coord.units.startswith(b"seconds since "):
                    raise ValueError("Supply standard calendar and seconds since UTC epoch")
                epoch = datetime.fromisoformat(coord.units.decode()[14:].replace("Z", "+00:00"))
                if epoch.utcoffset() is None or epoch.utcoffset().total_seconds() != 0:
                    raise ValueError("Specify a UTC epoch")
            elif coord.units != b"m":
                raise ValueError("Local coordinates must use metres")
            axis = read_values(coord)
            if not np.isfinite(axis).all():
                raise ValueError("Missing axis coordinate")
            if name == "depth":
                if coord.positive not in (b"up", b"down"):
                    raise ValueError("Declare the vertical direction")
                if coord.positive == b"up":
                    axis *= -1
            if len(axis) > 1 and axis[0] > axis[-1]:
                axis = axis[::-1]
                values = np.flip(values, axis=index)
            if not len(axis) or np.any(np.diff(axis) <= 0):
                raise ValueError("Expected finite monotonic coordinates")
            axes.append(axis)
        for var in (data, *(ds.variables[k] for k in data.dimensions)):
            if hasattr(var, "scale_factor") or hasattr(var, "add_offset"):
                raise ValueError("Unpack the input field before use")
    return epoch, axes, values


def interpolate(axes, values, point):
    """Omit zero-weight corners so a missing neighbour cannot poison an exact sample."""
    corners = []
    for axis, pos in zip(axes, point, strict=True):
        if not math.isfinite(pos) or pos < axis[0] or pos > axis[-1]:
            return None
        hi = int(np.searchsorted(axis, pos))
        if axis[hi] == pos:
            corners.append([(hi, 1)])
        else:
            fraction = (pos - axis[hi-1]) / (axis[hi] - axis[hi-1])
            corners.append([(hi-1, 1-fraction), (hi, fraction)])
    result = 0.0
    for corner in product(*corners):
        indices, weights = zip(*corner)
        result += values[indices] * math.prod(weights)
    return float(result) if math.isfinite(result) else None


def acquire(axes, values, station, times, tau):
    """Integrate each linear interval exactly, including knots between acquisitions."""
    if tau < 0 or not math.isfinite(tau):
        raise ValueError("Invalid response time")
    requested = list(times)
    if (not requested or requested[0] < 0 or any(not math.isfinite(t) for t in requested) or
            any(round(b * 1e9) <= round(a * 1e9) for a, b in zip(requested, requested[1:]))):
        raise ValueError("Expected increasing nonnegative sample times")
    samples = set(requested)
    knots = {t for t in axes[0] if requested[0] <= t <= requested[-1]}
    previous = state = last = None
    reset = False
    for t in sorted(samples | knots):
        value = interpolate(axes, values, (t, *station))
        if value is None:
            state = None
            reset = True
        elif state is None or tau == 0:
            state = value
        else:
            dt = t - last
            factor = -math.expm1(-dt / tau)
            state += (previous - state) * factor + (value - previous) * (1 - tau * factor / dt)
        previous, last = value, t
        if t in samples:
            yield t, state, reset and state is not None
            if state is not None:
                reset = False


def convert(path, output, station, times, tau=0, energy_j=0):
    if not math.isfinite(energy_j) or energy_j < 0:
        raise ValueError("Invalid acquisition energy")
    epoch, axes, values = read_grid(path)
    samples = list(acquire(axes, values, station, times, tau))
    if not any(value is not None for _, value, _ in samples):
        raise ValueError("No valid samples at station")
    with output.open("w") as f:
        f.write("timeNs,valueC\n")
        for t, value, _ in samples:
            if value is not None:
                f.write(f"{round(t * 1e9)},{float(value)!r}\n")
    report = dict(sha256=hashlib.sha256(path.read_bytes()).hexdigest(), epoch=epoch.isoformat(),
                  calendar="standard", unit="degC", depthNorthEastM=station, tauSeconds=tau,
                  validSeconds=[float(axes[0][0]), float(axes[0][-1])],
                  unavailableSeconds=[t for t, v, _ in samples if v is None],
                  resetSeconds=[t for t, _, reset in samples if reset],
                  acquisitions=len(samples), acquisitionEnergyJ=len(samples) * energy_j)
    output.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def monterey(directory):
    """Normalize the NOAA point series. The local origin is the instrument."""
    with Path(__file__).with_name("monterey.csv").open() as f:
        rows = list(csv.DictReader(f))
    dates = [datetime.fromisoformat(r["utc"].replace("Z", "+00:00")) for r in rows]
    grid = directory / "monterey.nc"
    with netcdf_file(grid, "w") as ds:
        ds.Conventions = "CF-1.11"
        for name in ("time", "depth", "y", "x"):
            ds.createDimension(name, len(rows) if name == "time" else 1)
            coord = ds.createVariable(name, "d", (name,))
            if name == "time":
                coord.calendar = "standard"
                coord.units = "seconds since " + dates[0].isoformat()
                coord[:] = [(t - dates[0]).total_seconds() for t in dates]
            else:
                coord.units = "m"
                coord[:] = [0]
                if name == "depth":
                    coord.positive = "down"
        data = ds.createVariable("temperature", "d", ("time", "depth", "y", "x"))
        data.standard_name = "sea_water_temperature"
        data.units = "degree_Celsius"
        data[:, 0, 0, 0] = [float(r["waterTemperatureC"]) for r in rows]
    output = directory / "field.csv"
    report = convert(grid, output, (0, 0, 0), range(0, 21601, 600), energy_j=0.005)
    report.update(source="NOAA/NDBC 46042 WTMP", sourceUrl="https://www.ndbc.noaa.gov/data/realtime2/46042.txt",
                  extractSha256=hashlib.sha256(Path(__file__).with_name("monterey.csv").read_bytes()).hexdigest(),
                  origin="Instrument location", missing="No unavailable readings in the extract",
                  reuse="NOAA public data, retain attribution")
    output.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("grid", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--depth-north-east", type=float, nargs=3, required=True)
    parser.add_argument("--period", type=int, required=True, help="Positive sampling interval in seconds")
    parser.add_argument("--stop", type=int, required=True, help="Last allowed simulation second")
    parser.add_argument("--tau", type=float, default=0)
    args = parser.parse_args()
    if args.period <= 0 or args.stop < 0:
        parser.error("Use a positive period and nonnegative stop")
    convert(args.grid, args.output, args.depth_north_east, range(0, args.stop + 1, args.period), args.tau)
