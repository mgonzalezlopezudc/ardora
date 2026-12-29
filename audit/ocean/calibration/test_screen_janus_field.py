# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the optimistic acquisition screen without network access."""

import json
from pathlib import Path
import unittest

from check_janus_field import half_width, read
import screen_janus_field as candidate

HERE = Path(__file__).resolve().parent


class FieldInventoryScreenTest(unittest.TestCase):
    def test_recorded_inventory_reproduces_blocked_disposition(self):
        imported, _ = read(HERE / "asko-results.json")
        expected, _ = read(HERE / "field-availability-screen.json")
        result = json.loads(json.dumps(candidate.screen(imported)))
        self.assertEqual(result, expected)
        self.assertEqual(result["asko"]["matching_version_and_duration"], 0)
        self.assertFalse(result["update_receiver_parameters"])
        sodac = result["sodac_mf"]
        self.assertIsNone(sodac["packet_version_from_raw_transmission"])
        self.assertFalse(sodac["optimistic_design"]["can_meet_minimum_attempt_count"])
        self.assertFalse(sodac["optimistic_design"]["can_meet_precision_even_at_zero_residual"])

    def test_optimistic_bound_agrees_with_existing_group_weight_rule(self):
        result = candidate.best_case(80, 2)
        self.assertEqual(result["optimistic_holdout_groups"], 32)
        self.assertEqual(result["optimistic_holdout_receiver_attempts"], 64)
        half, effective = half_width(dict.fromkeys(range(32), 2), 3)
        self.assertEqual(effective, 32)
        self.assertAlmostEqual(result["best_case_simultaneous_half_width"], half, places=14)
        self.assertFalse(candidate.best_case(597, 3)["can_meet_precision_even_at_zero_residual"])
        self.assertTrue(candidate.best_case(598, 3)["can_meet_precision_even_at_zero_residual"])

    def test_matching_labels_cannot_exceed_raw_profile_counters(self):
        imported, _ = read(HERE / "asko-results.json")
        first = next(iter(imported["deployments"].values()))
        modem = next(iter(first["logs"].values()))
        modem["tx_matches_ardora_version_and_duration"] = 1
        imported["ardora_u59"]["confirmed_frames_matching_version_and_duration"] = 1
        with self.assertRaisesRegex(ValueError, "matches exceed"):
            candidate.screen(imported)


if __name__ == "__main__":
    unittest.main()
