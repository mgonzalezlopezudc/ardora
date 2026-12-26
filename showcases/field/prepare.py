#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Rebuild the small field extracts. See data/README.md for the source files."""

import argparse
import csv
from datetime import datetime
import json
from pathlib import Path
import zipfile

import numpy as np
import openpyxl
from PIL import Image
import pyproj
import rasterio
from rasterio.warp import reproject, Resampling, transform_bounds
from scipy import ndimage

DATA = Path(__file__).resolve().parent / "data"
SCENES = {
    "golden-gate": ("10/S/EG/2025/12/S2B_10SEG_20251229_0_L2A", [-122.565, 37.775, -122.28, 37.925]),
    "heron": ("56/K/LV/2026/8/S2B_56KLV_20260811_0_L2A", [151.907, -23.455, 151.95, -23.429]),
}


def satellite(name, scene, bounds):
    url = f"https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/{scene}/TCI.tif"
    image = np.zeros((3, 800, 1200), dtype=np.uint8)
    with rasterio.Env(GDAL_DISABLE_READDIR_ON_OPEN="EMPTY_DIR", CPL_VSIL_CURL_ALLOWED_EXTENSIONS=".tif",
                      GDAL_HTTP_MAX_RETRY=2, GDAL_HTTP_TIMEOUT=60), rasterio.open(url) as src:
        box = transform_bounds("EPSG:4326", src.crs, *bounds)
        window = src.window(box[0]-40, box[1]-40, box[2]+40, box[3]+40).round_offsets().round_lengths()
        reproject(src.read(window=window), image, src_transform=src.window_transform(window), src_crs=src.crs,
                  dst_transform=rasterio.transform.from_bounds(*bounds, 1200, 800), dst_crs="EPSG:4326",
                  resampling=Resampling.bilinear)
    Image.fromarray(image.transpose(1, 2, 0)).save(DATA / (name + ".jpg"), quality=92)
    return bounds


def relief(name, elevations, spacing, levels, colours):
    # Shade from the northwest. Fill gaps only to compute slopes, then mask them.
    missing = ~np.isfinite(elevations)
    z = elevations[tuple(ndimage.distance_transform_edt(missing, return_distances=False, return_indices=True))]
    palette = np.array([list(bytes.fromhex(c)) for c in colours.split()])
    rgb = np.stack([np.interp(-z, levels, c) for c in palette.T], -1)
    hill = np.zeros_like(z)
    for sigma, weight in [(0.8, .70), (4, .45), (12, .29)]:
        y, x = np.gradient(ndimage.gaussian_filter(z, sigma), spacing)
        hill += weight * ((.72 + x + .96*y) / np.sqrt(1 + 4*(x*x + y*y)) - .72)
    hill = np.where(hill < 0, .69*np.tanh(hill*1.52), hill)[:, :, None]
    rgb = rgb*(1 + hill*.61) + hill*np.where(hill < 0, 18, 72)
    rgb[missing] = [104, 119, 128]
    Image.fromarray(np.uint8(np.clip(rgb, 0, 255))).save(DATA / (name + ".jpg"), quality=93)
    # Lossless two-byte depth lookup at native cell spacing. 65535 is no data.
    h = np.rint(-z).astype("uint16")
    h[missing] = 65535
    Image.fromarray(np.stack((h % 256, h // 256, h*0), -1).astype("uint8")).save(DATA / (name + ".png"))


def canvas_maps():
    # The NED editor resolves PNG and GIF figures. Keep the compact JPEGs
    # in the offline replay and use the same pixels on the Qtenv canvas.
    maps = DATA.parents[2] / "images/maps/field"
    maps.mkdir(parents=True, exist_ok=True)
    for name in ("canyon", "heron", "axial"):
        with Image.open(DATA / (name + ".jpg")) as image:
            image.save(maps / (name + ".png"))


def canyon(raw):
    def records(stem):
        return openpyxl.load_workbook(raw / f"MBCCE_{stem}.xlsx", data_only=True).active.values

    sites = {r[3]: r for r in records("DataReportFiles-WEB") if r[4] == "ADCP" and r[14] == 65}
    with zipfile.ZipFile(raw / "BathymetryB_5m_MontereyCanyon.zip") as archive:
        tif, = [name for name in archive.namelist() if name.endswith(".tif")]
        with rasterio.MemoryFile(archive.read(tif)) as mem, mem.open() as src:
            window = src.window(596300, 4070370, 604800, 4074450)
            z = src.read(1, window=window, masked=True).filled(np.nan)
            transform = src.window_transform(window)
            convert = pyproj.Transformer.from_crs(4326, src.crs, always_xy=True)
    relief("canyon", z, 5, [0, 60, 125, 225, 335, 460, 585, 680],
           "e6e5bb 9bdabb 46bcad 148f9e 115f84 0f436b 102a52 091735")
    result = {}
    for date, station, time, *_ in records("EventTiming"):
        if date in (datetime(2016, 1, 15), datetime(2016, 9, 1)) and station.startswith(("MS1_", "MS2_")):
            depth, lat, lon = sites[station][8:11]
            result.setdefault(date.strftime("%B"), {})[station[:3].lower()] = dict(
                detected=time.isoformat(), depth=depth, lat=lat, lon=lon)
    for row in [node for pair in result.values() for node in pair.values()]:
        x, y = ~transform * convert.transform(row["lon"], row["lat"])
        row["xy"] = [round(x/z.shape[1], 6), round(y/z.shape[0], 6)]
    return result


def axial(raw):
    with rasterio.open(raw / "axial.tif") as src:
        z = src.read(1, masked=True).filled(np.nan)
        bounds = list(src.bounds)
    relief("axial", z, 43, [1350, 1450, 1510, 1580, 1680, 1850, 2100, 2350],
           "fbeac2 f7b479 cd7055 8f4f60 5a4260 363e61 162d4d 0a1630")
    with (raw / "pressure.csv").open() as stream:
        table = csv.DictReader(stream)
        next(table)  # units
        rows = list(table)
    return dict(bounds=bounds, lat=float(rows[0]["latitude"]), lon=float(rows[0]["longitude"]),
                series=[[r["time"], round(float(r["botsflu_meandepth"]), 3)] for r in rows])


def tracks(raw):
    import zstandard
    names = {"MSC TERESA": "ship", "CETUS": "ferry", "HYDRUS": "second"}
    samples = {node: [] for node in names.values()}
    with zstandard.open(raw / "ais-2023-06-15.csv.zst", "rt") as stream:
        for r in csv.reader(stream):
            if r[7] in names and "03:35" <= r[1][11:] <= "04:10":
                t = int((datetime.fromisoformat(r[1]) - datetime(2023, 6, 15, 3, 38)).total_seconds())
                samples[names[r[7]]].append((t, float(r[3]), float(r[2])))
    for node, rows in samples.items():
        t, lat, lon = zip(*sorted(rows))
        if min(t) > 0 or max(t) < 1800 or max(np.diff(t)) > 75:
            raise ValueError(f"Check coverage of {node}")
        times = [0, *(s for s in t if 0 < s < 1800), 1800]
        with (DATA / f"{node}.csv").open("w") as out:
            out.write("latitude,longitude,altitude,time\n")
            for s in times:
                out.write(f"{np.interp(s,t,lat):.8f},{np.interp(s,t,lon):.8f},0,{s}\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    raw = parser.parse_args().raw
    tracks(raw)
    sites = {name: satellite(name, *scene) for name, scene in SCENES.items()}
    sites.update(canyon=canyon(raw), axial=axial(raw))
    canvas_maps()
    (DATA / "sites.json").write_text(json.dumps(sites, indent=2, allow_nan=False) + "\n")
