#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Extract the A Coruña replay window from the IHM 16 m GeoTIFF."""

import argparse
import csv
import hashlib
import io
from itertools import product
import json
import math
from pathlib import Path

import numpy as np
import rasterio
from rasterio.warp import transform
from rasterio.windows import Window

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "../../vdes/coruna/MBAR2024_16_ES400412_EPSG3395.tif"
SHA256 = "536187c4285c58cd061d09bf33629e278183c2ca1c6092d8c9dbaedf95046ce5"
CREDIT = "Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es"
LON, LAT = -8.370, 43.363


# Approximate centreline on the port chart. The outer end uses IHM light 03590.
WALL = [[-8.38528, 43.36910], [-8.374683, 43.36505]]


def breakwater():
    # PhysicalEnvironment centres a polyhedron around its bounding box.
    # Supply the centre and relative vertices directly in the ship’s ECEF frame.
    (lon1, lat1), (lon2, lat2) = WALL
    a, b = np.array(transform(4979, 4978, [lon1, lon2], [lat1, lat2], [-12, -12])).T
    centre = (a + b) / 2
    length = b - a
    across = np.cross(centre, length)
    across /= np.linalg.norm(across)
    up = np.cross(length, across)
    up /= np.linalg.norm(up)

    def coordinates(point):
        return " ".join(f"{value:.5f}" for value in point)

    vertices = "\n      ".join(coordinates(i * length / 2 + j * 15 * across + k * 16 * up)
                               for i, j, k in product([-1, 1], repeat=3))
    return f"""<config>
  <!-- Earth-centred WGS84 metres. An idealized 30 m wide solid along the breakwater. -->
  <object name="Dique de Abrigo" material="concrete" position="center {coordinates(centre)}"
      shape="polyhedron
      {vertices}"/>
</config>
""".encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=SOURCE)
    parser.add_argument("--output", type=Path, default=HERE / "data")
    args = parser.parse_args()
    if hashlib.sha256(args.source.read_bytes()).hexdigest() != SHA256:
        raise ValueError("Expected the 2024 ES400412 16 m GeoTIFF. Check the edition and registration.")

    with rasterio.open(args.source) as raster:
        if (raster.crs.to_epsg() != 3395 or raster.res != (16, 16) or raster.tags()["AREA_OR_POINT"] != "Point"
                or raster.descriptions != ("Depth",) or raster.units != ("m",)):
            raise ValueError("Unexpected projection, pixel registration or band")
        # Cover the replay viewport and keep the original pixel centres.
        xs, ys = transform(4326, 3395, [LON, -8.393, -8.362], [LAT, 43.375, 43.354])
        top, left = raster.index(xs[1], ys[1])
        bottom, right = raster.index(xs[2], ys[2])
        window = Window(left, top, right - left + 1, bottom - top + 1)
        depths = raster.read(1, window=window, masked=True)
        x, y = raster.xy(top, left)

    # Inverse scale of ellipsoidal World Mercator at E4CO. The local
    # approximation is for this small window only. Depths need no scaling.
    phi = math.radians(LAT)
    scale = math.cos(phi) / math.sqrt(1 - 6.6943799901413165e-3 * math.sin(phi)**2)
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator="\n")
    for row in depths:
        writer.writerow("-9999" if masked else "land" if z >= 0 else str(-z)
                        for z, masked in zip(row.data, row.mask))
    content = stream.getvalue().encode()
    wall = breakwater()
    manifest = {
        "frameId": "coruna-e4co-mbar24-east-south-up",
        "anchor": {"longitudeDeg": LON, "latitudeDeg": LAT},
        "originX": (x - xs[0]) * scale, "originY": (ys[0] - y) * scale,
        "dx": 16 * scale, "dy": 16 * scale, "nx": window.width, "ny": window.height,
        "nodata": "-9999", "surfaceZ": 0, "units": "m",
        "verticalDatum": "IHM Superficie de Referencia Vertical Hidrográfica (SRVH)",
        "source": {
            "dataset": "Instituto Hidrográfico de la Marina, MBAR24 ES400412",
            "version": "2024", "sha256": SHA256,
            "url": "https://cdihm.cnig.es/CentroDescargasIHM/detalleArchivo?sec=2066",
            "license": "CC BY-NC 4.0 https://ideihm.covam.es/documentos/LICENCIA_GENERICA_MBAR24_CDIHM.pdf",
            "preprocessing": "Crop EPSG:3395 at native resolution. Scale horizontal offsets at E4CO. Negate wet elevations.",
            "firstRow": top, "firstColumn": left,
        },
        "abstract": "Local seabed grid for the A Coruña simulation. " + CREDIT,
        "lineage": "ES400412, 16 m GeoTIFF. " + CREDIT,
        "accessConstraints": "Noncommercial use only. Unsuitable for navigation. " + CREDIT,
        "breakwater": {"centreline": WALL, "sha256": hashlib.sha256(wall).hexdigest()},
        "depthSha256": hashlib.sha256(content).hexdigest(),
    }
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "breakwater.xml").write_bytes(wall)
    (args.output / "depth.csv").write_bytes(content)
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
