# SPDX-License-Identifier: LGPL-3.0-or-later
"""Controls for the stochastic fields, link budget and profile compatibility."""

import json
from math import inf, log10, nan
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from showcases.acousticsensitivity.channel import Channel, CHIP_S, FRAME_S, MODES, receive
from showcases.acousticsensitivity.study import metrics, run


class ChannelTest(unittest.TestCase):
    def test_outage_and_global_replay(self):
        for mode in MODES:
            self.assertTrue(Channel(1, mode, loss=0)(0, 0))
            self.assertFalse(Channel(1, mode, loss=1)(0, 0))
            field = Channel(1, mode)
            forward = [field(t, 9) for t in range(128)]
            self.assertEqual(forward[::-1], [field(t, 9) for t in reversed(range(128))])
            retries = [field(t, 9, 1) for t in range(128)]
            self.assertEqual(forward == retries, mode != "independent")

    def test_tile_and_sector_edges(self):
        for mode in ("spatial", "spatiotemporal", "sector"):
            link = Channel(42, mode)
            def trace(i):
                return [link(t, i) for t in range(100)]
            self.assertEqual(trace(0), trace(9))
            self.assertEqual(trace(54), trace(63))
            self.assertNotEqual(trace(63), trace(64))
            self.assertEqual(trace(1) == trace(2), mode == "sector")

    def test_persistence_limits(self):
        fixed = Channel(7, "temporal", persistence=1)
        fresh = Channel(7, "temporal", persistence=0)
        baseline = Channel(7, "independent")
        for t in range(64):
            self.assertEqual(fixed(t, 7), fixed(0, 7))
            self.assertEqual(fresh(t, 7), baseline(t, 7))

    def test_receiver_boundaries(self):
        self.assertEqual(FRAME_S, 1.1)
        self.assertEqual(receive(150, 0).delay_s, 0.1)
        self.assertEqual(receive(0, 0).power_dbm, -30)
        self.assertEqual(receive(1, 0, noise_dbm=-40).per, 0)
        self.assertEqual(receive(1, 0, noise_dbm=-35).per, 1)
        self.assertTrue(receive(1, 0.5, noise_dbm=-37.5).success)
        self.assertFalse(receive(1, 0.499, noise_dbm=-37.5).success)
        self.assertTrue(receive(1, 0, tx_dbm=-90, noise_dbm=-110).success)
        self.assertFalse(receive(1, 0, tx_dbm=-90.01, noise_dbm=-110).success)
        self.assertEqual(receive(1000, 0).spread_s, 0)
        self.assertGreater(receive(1000, 0, surface_power=0.5).spread_s, 0)
        self.assertAlmostEqual(receive(1, 0, radial_mps=1500 * 20 / 11520).power_dbm,
                               -30 - 10 * log10(2))
        for sign in (-1, 1):
            self.assertAlmostEqual(receive(1, 0, offset_s=sign * CHIP_S / 2).power_dbm,
                                   -30 - 10 * log10(4))

    def test_bad_inputs(self):
        for params in ({"mode": "bad"}, {"mode": "sector", "loss": nan},
                       {"mode": "temporal", "persistence": 1.01}):
            with self.assertRaises(ValueError):
                Channel(7, **params)
        with self.assertRaises(ValueError):
            Channel(0, "temporal")(-1, 0)
        for kwargs in ({"distance_m": -1}, {"distance_m": inf}, {"draw": 1},
                       {"draw": -0.01}, {"offset_s": CHIP_S}, {"speed_mps": 0}):
            with self.assertRaises(ValueError):
                receive(**({"distance_m": 1000, "draw": 0} | kwargs))
        with self.assertRaises(ValueError):
            metrics([[True, False]])

    def test_matched_panel(self):
        panel = run(117)
        for mode in ("sector", "spatial", "spatiotemporal"):
            self.assertEqual(panel[mode]["loss"], panel[mode]["whole_tile"])
        self.assertGreater(panel["temporal"]["both_frames"], panel["independent"]["both_frames"])
        self.assertGreater(panel["burst"]["loss"], panel["direct"]["loss"])
        self.assertLess(panel["echo"]["loss"], panel["burst"]["loss"])
        self.assertGreater(panel["doppler"]["loss"], panel["echo"]["loss"])
        self.assertGreater(panel["timing"]["loss"], panel["doppler"]["loss"])

    def test_asko_exclusion(self):
        evidence = json.loads((ROOT / "audit/ocean/calibration/asko-results.json").read_text())
        profile = evidence["ardora_u59"]
        self.assertEqual(profile["required_baseline_duration_us"], round(FRAME_S * 1e6))
        self.assertEqual(profile["required_packet_version"], 4)
        self.assertEqual(profile["confirmed_frames_matching_version_and_duration"], 0)
        self.assertEqual(profile["eligible_paired_attempts"], 0)


if __name__ == "__main__":
    unittest.main()
