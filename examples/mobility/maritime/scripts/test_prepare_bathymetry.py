#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import json
import hashlib
import importlib.util
import math
import tempfile
import unittest
from pathlib import Path

from prepare_bathymetry import BathymetryGrid, main
from test_underwater_coordinates import local_coordinates


def sample_manifest():
    return {
        "frameId": "synthetic-east-south-up",
        "originX": 10, "originY": 20, "dx": 2, "dy": 4,
        "nx": 3, "ny": 3, "surfaceZ": 0, "nodata": "-9999",
        "verticalDatum": "synthetic local surface",
        "source": {"dataset": "synthetic", "version": "1", "license": "CC0",
                   "sha256": "0" * 64, "preprocessing": "synthetic fixture"},
    }


ROWS = [["20", "40", "60"], ["40", "land", "60"], ["-9999", "20", "40"]]


class BathymetryGridTest(unittest.TestCase):
    def setUp(self):
        self.grid = BathymetryGrid(sample_manifest(), ROWS)

    def test_centres_and_axis_orientation(self):
        self.assertEqual(self.grid.lookup(10, 20), ("wet", 20))
        self.assertEqual(self.grid.lookup(12, 20), ("wet", 40))
        self.assertEqual(self.grid.lookup(12, 24), ("land", None))
        self.assertEqual(self.grid.lookup(10, 28), ("nodata", None))
        self.assertEqual(self.grid.lookup(14, 28), ("wet", 40))

    def test_boundaries_and_outside(self):
        self.assertEqual(self.grid.lookup(9, 18), ("wet", 20))
        self.assertEqual(self.grid.lookup(11 - 1e-8, 20), ("wet", 20))
        self.assertEqual(self.grid.lookup(11, 20), ("wet", 40))
        self.assertEqual(self.grid.lookup(10, 22 - 1e-8), ("wet", 20))
        self.assertEqual(self.grid.lookup(10, 22), ("wet", 40))
        for point in [(9 - 1e-8, 20), (15, 20), (10, 18 - 1e-8), (10, 30)]:
            self.assertEqual(self.grid.lookup(*point), ("outside", None))
        with self.assertRaises(ValueError):
            self.grid.lookup(math.nan, 20)
        edge = math.nextafter(self.grid.max_x, -math.inf)
        self.assertEqual(self.grid.lookup(edge, 20), ("wet", 60))

    def test_rejects_bad_metadata_and_rows(self):
        for field, value in (("dx", 0), ("dy", math.inf), ("nx", True), ("surfaceZ", math.nan)):
            manifest = sample_manifest()
            manifest[field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                BathymetryGrid(manifest, ROWS)
        with self.assertRaises(ValueError):
            BathymetryGrid(sample_manifest(), ROWS[:2])
        for invalid in ("0", "-1", "nan", "inf", "unknown"):
            with self.subTest(value=invalid), self.assertRaises(ValueError):
                BathymetryGrid(sample_manifest(), [[invalid, "40", "60"], *ROWS[1:]])
        with self.assertRaises(ValueError):
            BathymetryGrid(sample_manifest(), ROWS, expected_frame="different")
        manifest = sample_manifest()
        manifest["nodata"] = " -9999 "
        with self.assertRaises(ValueError):
            BathymetryGrid(manifest, ROWS)

    def test_normalized_depth_conflicts_with_nodata(self):
        grid = BathymetryGrid(dict(sample_manifest(), nodata="20.0", nx=2, ny=1), [["20", "20.0"]])
        with tempfile.TemporaryDirectory() as output:
            with self.assertRaisesRegex(ValueError, "collides"):
                grid.write(output)
            self.assertEqual(list(Path(output).iterdir()), [])

    def test_publication_and_rejected_replacement(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            manifest = root / "input.json"
            depths = root / "input.csv"
            manifest.write_text(json.dumps(sample_manifest()), encoding="utf-8")
            depths.write_text("\n".join(",".join(row) for row in ROWS) + "\n", encoding="utf-8")
            output = root / "output"
            main(["--manifest", str(manifest), "--depth-csv", str(depths),
                  "--output-dir", str(output), "--frame-id", "synthetic-east-south-up"])
            original = [(output / name).read_bytes() for name in ("manifest.json", "depth.csv")]
            loaded = BathymetryGrid.load(output / "manifest.json", output / "depth.csv")
            self.assertEqual(loaded.cells, self.grid.cells)
            depths.write_text("20,40,-3\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                main(["--manifest", str(manifest), "--depth-csv", str(depths),
                      "--output-dir", str(output)])
            self.assertEqual(original, [(output / name).read_bytes() for name in ("manifest.json", "depth.csv")])


@unittest.skipUnless(importlib.util.find_spec("rasterio") and importlib.util.find_spec("pyproj"),
                     "optional rasterio and pyproj are needed for geographic conversion")
class GeographicBathymetryTest(unittest.TestCase):
    def test_crop_and_independent_local_controls(self):
        import rasterio
        from convert_geographic_bathymetry import convert, local_to_geographic
        from pyproj import Transformer

        fixture = Path(__file__).resolve().parents[3] / "underwatermobility/data/geographic"
        config = json.loads((fixture / "config.json").read_text(encoding="utf-8"))
        manifest, rows = convert(fixture / "gebco2025-crop.tif", config)
        expected = BathymetryGrid.load(fixture / "local/manifest.json", fixture / "local/depth.csv")
        self.assertEqual(BathymetryGrid(manifest, rows).cells, expected.cells)
        # Independently solve the geographic point with direct WGS84 ECEF
        # formulas, and manually index the north-up source grid. Controls
        # cover the anchor and centres near each of the four extent edges.
        anchor = (40.0, -9.0, 0.0)
        transform = Transformer.from_pipeline(
            "+proj=pipeline +step +proj=unitconvert +xy_in=deg +xy_out=rad "
            "+step +proj=cart +ellps=WGS84 +step +proj=topocentric +ellps=WGS84 "
            "+lat_0=40 +lon_0=-9 +h_0=0")
        with rasterio.open(fixture / "gebco2025-crop.tif") as raster:
            data = raster.read(1)
            for x, y in ((0, 0), (-600, 0), (600, 0), (0, -600), (0, 600),
                         (-600, -600), (600, -600), (-600, 600), (600, 600)):
                lat, lon = 40.0-y/111035, -9.0+x/85394
                for _ in range(5):
                    east, south, _ = local_coordinates(lat, lon, 0, anchor)
                    east_lat, south_lat, _ = local_coordinates(lat+1e-5, lon, 0, anchor)
                    east_lon, south_lon, _ = local_coordinates(lat, lon+1e-5, 0, anchor)
                    a, b = (east_lat-east)/1e-5, (east_lon-east)/1e-5
                    c, d = (south_lat-south)/1e-5, (south_lon-south)/1e-5
                    determinant = a*d-b*c
                    lat += ((x-east)*d-b*(y-south))/determinant
                    lon += (a*(y-south)-(x-east)*c)/determinant
                east, south, _ = local_coordinates(lat, lon, 0, anchor)
                self.assertLess(math.hypot(east-x, south-y), 0.1*min(config["dx"], config["dy"]))
                generated_lon, generated_lat = local_to_geographic(transform, x, -y, 0)
                east, south, _ = local_coordinates(generated_lat, generated_lon, 0, anchor)
                self.assertLess(math.hypot(east-x, south-y), 0.1*min(config["dx"], config["dy"]))
                col = math.floor((lon-raster.bounds.left)/raster.res[0])
                row = math.floor((raster.bounds.top-lat)/raster.res[1])
                self.assertEqual(expected.lookup(x, y), ("wet", -float(data[row, col])))
        self.assertEqual(expected.lookup(0, 0), ("wet", 36.0))

        invalid = dict(config)
        invalid["source"] = dict(config["source"], sha256="0" * 64)
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            convert(fixture / "gebco2025-crop.tif", invalid)
        invalid = dict(config, verticalConversion="")
        with self.assertRaisesRegex(ValueError, "datum"):
            convert(fixture / "gebco2025-crop.tif", invalid)
        invalid = dict(config, originX=3000)
        with self.assertRaisesRegex(ValueError, "extent"):
            convert(fixture / "gebco2025-crop.tif", invalid)

    def test_output_row_crosses_coordinate_batch(self):
        import rasterio
        from pyproj import Transformer
        from convert_geographic_bathymetry import convert, local_to_geographic

        fixture = Path(__file__).resolve().parents[3] / "underwatermobility/data/geographic"
        config = json.loads((fixture / "config.json").read_text())
        config.update(nx=257, ny=256, originX=-128, originY=-128, dx=1, dy=1)
        _, rows = convert(fixture / "gebco2025-crop.tif", config)
        self.assertEqual(len(rows), 256)
        self.assertTrue(all(len(row) == 257 for row in rows))
        transform = Transformer.from_pipeline(
            "+proj=pipeline +step +proj=unitconvert +xy_in=deg +xy_out=rad "
            "+step +proj=cart +ellps=WGS84 +step +proj=topocentric +ellps=WGS84 "
            "+lat_0=40 +lon_0=-9 +h_0=0")
        with rasterio.open(fixture / "gebco2025-crop.tif") as raster:
            for index in (65534, 65535, 65536, 65537, 65791):
                j, i = divmod(index, config['nx'])
                lon, lat = local_to_geographic(transform, -128+i, -(-128+j), 0)
                elevation = next(raster.sample([(lon, lat)], masked=True))[0]
                expected = ('-9999' if bool(getattr(elevation, 'mask', False)) else
                            'land' if float(elevation) >= 0 else repr(-float(elevation)))
                self.assertEqual(rows[j][i], expected)

    def test_rotated_sparse_raster_matches_scalar_sampling(self):
        import numpy as np
        import rasterio
        from affine import Affine
        from pyproj import Transformer
        from convert_geographic_bathymetry import convert, local_to_geographic

        fixture = Path(__file__).resolve().parents[3] / "underwatermobility/data/geographic"
        config = json.loads((fixture / "config.json").read_text())
        config.update(nx=5, ny=4, originX=-600, originY=-450, dx=300, dy=300)
        config['anchor']['ellipsoidalAltitudeM'] = 15
        transform = Transformer.from_pipeline(
            "+proj=pipeline +step +proj=unitconvert +xy_in=deg +xy_out=rad "
            "+step +proj=cart +ellps=WGS84 +step +proj=topocentric +ellps=WGS84 "
            "+lat_0=40 +lon_0=-9 +h_0=15")
        # A large rotated source forces the converter to split source windows.
        affine = Affine.translation(-9, 40) @ Affine.rotation(12) @ Affine.scale(.00001, -.00001) @ Affine.translation(-1024, -1024)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'source.tif'
            data = np.full((2048, 2048), -20, dtype='int16')
            with rasterio.open(path, 'w', driver='GTiff', width=2048, height=2048,
                               count=1, dtype='int16', nodata=-9999, crs='EPSG:4326', transform=affine) as raster:
                for j in range(config['ny']):
                    for i in range(config['nx']):
                        lon, lat = local_to_geographic(transform, -600+i*300, -(-450+j*300), 15)
                        r, c = raster.index(lon, lat)
                        data[r, c] = (-9999, 4, -20)[(i+j) % 3]
                raster.write(data, 1)
            config['source']['sha256'] = hashlib.sha256(path.read_bytes()).hexdigest()
            _, actual = convert(path, config)
            expected = []
            with rasterio.open(path) as raster:
                for j in range(config['ny']):
                    row = []
                    for i in range(config['nx']):
                        lon, lat = local_to_geographic(transform, -600+i*300, -(-450+j*300), 15)
                        value = next(raster.sample([(lon, lat)], masked=True))[0]
                        row.append('-9999' if bool(getattr(value, 'mask', False)) else
                                   'land' if float(value) >= 0 else repr(-float(value)))
                    expected.append(row)
            self.assertEqual(actual, expected)
            # The anchor lies on a pixel corner in this rotated transform.
            centre = dict(config, originX=0, originY=0, nx=1, ny=1, dx=1, dy=1)
            _, centre_rows = convert(path, centre)
            with rasterio.open(path) as raster:
                lon, lat = local_to_geographic(transform, 0, 0, 15)
                value = next(raster.sample([(lon, lat)], masked=True))[0]
                expected_value = ('-9999' if bool(getattr(value, 'mask', False)) else
                                  'land' if float(value) >= 0 else repr(-float(value)))
            self.assertEqual(centre_rows, [[expected_value]])
            with self.assertRaisesRegex(ValueError, 'outside source raster'):
                convert(path, dict(config, originX=1950, originY=0, nx=1, ny=1, dx=1, dy=1))


if __name__ == "__main__":
    unittest.main()
