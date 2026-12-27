# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent field, response and observation-trace checks."""
import math
from pathlib import Path
import tempfile
import unittest

import numpy as np
from scipy.io import netcdf_file

import field


class GridTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "grid.nc"
        self.output = self.path.with_suffix(".csv")
        with netcdf_file(self.path, "w") as ds:
            ds.Conventions = "CF-1.11"
            names = ("time", "depth", "y", "x")
            axes = ([0, 2, 4], [-4, -2], [4, 0], [0, 8])
            for name, axis in zip(names, axes):
                ds.createDimension(name, len(axis))
                var = ds.createVariable(name, "d", (name,))
                var[:] = axis
                var.units = "m"
                if name == "depth":
                    var.positive = "up"
                if name == "time":
                    var.units = "seconds since 2020-01-01T00:00:00Z"
                    var.calendar = "standard"
            t, z, y, x = np.meshgrid(*axes, indexing="ij")
            data = ds.createVariable("temperature", "d", names)
            data.units = "degree_Celsius"
            data.standard_name = "sea_water_temperature"
            data._FillValue = -999
            data[:] = 1 + 2*t - 3*z + 4*y + 5*x

    def test_affine(self):
        _, axes, values = field.read_grid(self.path)
        self.assertEqual(field.interpolate(axes, values, (1, 3, 2, 4)), 40)
        self.assertEqual(field.interpolate(axes, values, (4, 4, 4, 8)), 77)
        self.assertEqual(field.interpolate(axes, values, (0, 2, 0, 0)), 7)
        for point in [(5, 2, 0, 0), (0, 1, 0, 0), (0, 2, 5, 0), (0, 2, 0, -1)]:
            self.assertIsNone(field.interpolate(axes, values, point))

    def test_gap(self):
        with netcdf_file(self.path, "a") as ds:
            ds.variables["temperature"][1, 1, 1, 0] = -999
        _, axes, values = field.read_grid(self.path)
        self.assertIsNone(field.interpolate(axes, values, (1, 3, 2, 4)))
        self.assertEqual(field.interpolate(axes, values, (2, 2, 0, 8)), 51)
        report = field.convert(self.path, self.output, (2, 0, 0), range(5), 1, 0.1)
        self.assertEqual(report["unavailableSeconds"], [1, 2, 3])
        self.assertEqual(report["resetSeconds"], [4])
        self.assertEqual(report["acquisitionEnergyJ"], 0.5)
        self.assertEqual(self.output.read_text(), "timeNs,valueC\n0,7.0\n4000000000,15.0\n")

    def test_lag(self):
        _, axes, values = field.read_grid(self.path)
        # Input 7 + 2t, initial equilibrium, tau = 2.
        reading = list(field.acquire(axes, values, (2, 0, 0), [0, 4], 2))[-1][1]
        self.assertAlmostEqual(reading, 15 - 4*(1-math.exp(-2)))
        # A triangular excursion hidden between acquisitions has a nonzero response.
        values[2] = values[0]
        reading = list(field.acquire(axes, values, (2, 0, 0), [0, 4], 2))[-1][1]
        self.assertAlmostEqual(reading, 7 + 4*(1-math.exp(-1))**2)

    def test_valid_range(self):
        with netcdf_file(self.path, "a") as ds:
            var = ds.variables["temperature"]
            var.valid_range = np.array([7., 15.])
            var[1, 1, 1, 0] = 999
        _, axes, values = field.read_grid(self.path)
        self.assertEqual(field.interpolate(axes, values, (0, 2, 0, 0)), 7)
        self.assertIsNone(field.interpolate(axes, values, (0, 2, 0, 4)))
        self.assertEqual(list(field.acquire(axes, values, (2, 0, 0), range(5), 1)),
                         [(0, 7, False), (1, None, False), (2, None, False),
                          (3, None, False), (4, 15, True)])

    def test_valid_limits(self):
        with netcdf_file(self.path, "a") as ds:
            var = ds.variables["temperature"]
            var.valid_min = 8.
            var.valid_max = 14.
        _, axes, values = field.read_grid(self.path)
        self.assertEqual([field.interpolate(axes, values, (t, 2, 0, 0)) for t in (0, 2, 4)],
                         [None, 11, None])
        with netcdf_file(self.path, "a") as ds:
            ds.variables["x"].valid_max = 7.
        with self.assertRaises(ValueError):
            field.read_grid(self.path)

    def test_bad_bounds(self):
        with netcdf_file(self.path, "a") as ds:
            ds.variables["temperature"].valid_range = np.array([15., 7.])
        with self.assertRaises(ValueError):
            field.read_grid(self.path)
        with netcdf_file(self.path, "a") as ds:
            var = ds.variables["temperature"]
            var.valid_range = np.array([7., 15.])
            var.valid_min = 7.
        with self.assertRaises(ValueError):
            field.read_grid(self.path)

    def test_multiple_sentinels(self):
        with netcdf_file(self.path, "a") as ds:
            var = ds.variables["temperature"]
            var.missing_value = np.array([-99., -88.])
            var[0, 0, 0, :] = [-88, -99]
        _, axes, values = field.read_grid(self.path)
        for x in (0, 4, 8):
            self.assertIsNone(field.interpolate(axes, values, (0, 4, 4, x)))
        with netcdf_file(self.path, "a") as ds:
            ds.variables["x"].missing_value = np.array([8., -1.])
        with self.assertRaises(ValueError):
            field.read_grid(self.path)

    def test_invalid(self):
        for times in [[1, 1], [1, 0], [0, 1e-12], [math.nan], [-1], [5]]:
            with self.assertRaises(ValueError):
                field.convert(self.path, self.output, (2, 0, 0), times)
        with netcdf_file(self.path, "a") as ds:
            ds.variables["depth"].positive = "left"
        with self.assertRaises(ValueError):
            field.read_grid(self.path)


if __name__ == "__main__":
    unittest.main()
