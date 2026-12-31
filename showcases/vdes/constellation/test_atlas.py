# SPDX-License-Identifier: LGPL-3.0-or-later
import heapq
import math
import unittest
from unittest.mock import patch

from atlas import atlas, routes
from generate_leo_pass import RE_KM, elevation_deg, ground_ecef_m, sat_ecef_m
from network_study import earth_clear


class AtlasTest(unittest.TestCase):
    def test_occlusion_and_next_hop(self):
        station = ground_ecef_m(0, 0)
        sats = [tuple(x * 1.15 for x in ground_ecef_m(0, lng)) for lng in (0, 40, 180)]
        direct = routes(sats, [station], 10, False)
        routed = routes(sats, [station], 10)
        self.assertEqual(direct[0], routed[0])
        self.assertTrue(math.isinf(direct[1][0]))
        self.assertEqual(routed[1][1:], (0, 0))
        self.assertTrue(math.isinf(routed[2][0]))

    def test_matched_samples(self):
        direct = atlas(samples=3, grid=30, crosslinks=False)
        routed = atlas(samples=3, grid=30)
        for a, b in zip(direct["cells"], routed["cells"]):
            self.assertLessEqual(a["coverage"], b["coverage"])
            self.assertGreaterEqual(a["outage_s"], b["outage_s"])
            for c in (a, b):
                self.assertEqual(c["delay_ms"] is None, c["coverage"] == 0)
                self.assertLessEqual(c["outage_s"], 540)


class AtlasRegressionTest(unittest.TestCase):
    @staticmethod
    def exhaustive_routes(sats, stations, mask, crosslinks=True):
        best = [(math.inf, None, None)] * len(sats)
        heap = [(math.dist(point, sat), station, i, -1)
                for i, sat in enumerate(sats) for station, point in enumerate(stations)
                if elevation_deg(point, sat) >= mask]
        heapq.heapify(heap)
        while heap:
            distance, station, i, via = heapq.heappop(heap)
            if distance >= best[i][0]:
                continue
            best[i] = (distance, station, via)
            if crosslinks:
                for j, other in enumerate(sats):
                    if best[j][0] > distance and earth_clear(sats[i], other):
                        heapq.heappush(heap, (distance + math.dist(sats[i], other), station, j, i))
        return best

    def test_crosslink_tangency_coincidence_and_ties(self):
        radius = RE_KM * 1000
        horizon = math.degrees(math.acos(1 / 1.15))
        station = ground_ecef_m(0, 0)
        for offset in (-1e-8, 0, 1e-8):
            sats = [tuple(x * 1.15 for x in ground_ecef_m(0, lng))
                    for lng in (0, 2 * horizon + offset, 0)]
            self.assertEqual(routes(sats, [station, station], 0),
                             self.exhaustive_routes(sats, [station, station], 0))
        sats = [(radius * f, 0, 0) for f in (1, 1.15, 0.9)]
        self.assertEqual(routes(sats, [station], 0), self.exhaustive_routes(sats, [station], 0))

    def test_exhaustive_cells_poles_wrap_and_boundaries(self):
        boundary = elevation_deg(ground_ecef_m(5, 15), (RE_KM * 1150, 0, 0))
        cases = [(90, 0, 0, 10), (-90, 0, 10, 10), (0, 180, 0, 10),
                 (0, -180, 10, 10), (0, 0, boundary, 10), (25, 30, 89.9, 1),
                 (0, 0, 0, 180)]
        for lat, lon, mask, grid in cases:
            sat = tuple(x * 1.15 for x in ground_ecef_m(lat, lon))
            costs = [(0.0, 0, -1)] * 48
            with self.subTest(lat=lat, lon=lon, mask=mask, grid=grid), \
                    patch("atlas.sat_ecef_m", return_value=sat), \
                    patch("atlas.routes", return_value=costs):
                result = atlas(samples=1, grid=grid, mask=mask)
                for cell in result["cells"]:
                    point = ground_ecef_m(cell["lat"], cell["lon"])
                    visible = elevation_deg(point, sat) >= mask
                    self.assertEqual(cell["coverage"], int(visible))
                    self.assertEqual(cell["stations"], [0] if visible else [])
                    self.assertEqual(cell["delay_ms"], math.dist(sat, point) / 299792.458
                                     if visible else None)
                    self.assertEqual(cell["outage_s"], 0 if visible else 180)

    def test_multiple_samples_against_exhaustive_search(self):
        stations = [ground_ecef_m(*site) for site in [(38, -9), (1, 104), (21, -158), (-34, 18)]]
        for crosslinks in (False, True):
            with self.subTest(crosslinks=crosslinks):
                result = atlas(samples=3, step=137, grid=10, mask=10, crosslinks=crosslinks)
                candidates_by_tick = []
                for tick in range(3):
                    sats = [sat_ecef_m(tick * 137, altitude, tilt, plane * 60, slot * 45 + plane * 15)
                            for altitude, tilt in [(850, 53), (1100, 87)]
                            for plane in range(3) for slot in range(8)]
                    candidates_by_tick.append((sats, self.exhaustive_routes(sats, stations, 10, crosslinks)))
                for cell in result["cells"]:
                    point = ground_ecef_m(cell["lat"], cell["lon"])
                    choices = []
                    outage = longest = 0
                    for sats, costs in candidates_by_tick:
                        candidates = [(length + math.dist(sat, point), station)
                                      for sat, (length, station, _) in zip(sats, costs)
                                      if math.isfinite(length) and elevation_deg(point, sat) >= 10]
                        if candidates:
                            choices.append(min(candidates))
                            outage = 0
                        else:
                            outage += 137
                            longest = max(longest, outage)
                    self.assertEqual(cell["coverage"], len(choices) / 3)
                    self.assertEqual(cell["outage_s"], longest)
                    self.assertEqual(cell["stations"], sorted({choice[1] for choice in choices}))
                    delay = 0
                    for length, _ in choices:
                        delay += length / 299792.458
                    self.assertEqual(cell["delay_ms"], delay / len(choices) if choices else None)
