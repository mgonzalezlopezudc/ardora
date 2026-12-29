# SPDX-License-Identifier: LGPL-3.0-or-later
"""Boundary checks for the Observatory IX generator, replay and reduction."""
from dataclasses import replace
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from observatoryix import run as study


class StudyTest(unittest.TestCase):
    def test_controls(self):
        pair, square, silent, bias, blackout = study.controls()
        self.assertEqual((pair["pair_p95_min"], pair["adaptive_p95_min"]), (5, 25))
        self.assertEqual(square["adaptive_persistent"], 0)
        self.assertEqual(silent["events"], 0)
        self.assertEqual(bias["adaptive_persistent"], 30)
        self.assertIsNone(bias["adaptive_p95_min"])
        self.assertEqual(blackout["failed"], blackout["offered"])
        self.assertEqual(blackout["received"], 0)

    def test_budget_charged_on_failure_and_reset_daily(self):
        case = study.Case("closed", "none", 2, 3000)
        high = ((0, 3), (1, 3), (2, 3), (72, 3))
        _, ledger = study.transmit(899, case, high)
        self.assertEqual(ledger["denied"], 1)
        self.assertEqual(ledger["failed"], 3)
        self.assertEqual(ledger["radio_uJ"], 4500)

    def test_capacity_changes_only_admission(self):
        case = study.Case("open", "none", 2, 9000)
        high = ((0, 0), (0, 1), (0, 8), (0, 9), (1, 1))
        limited, ledger = study.transmit(899, case, high)
        full, reference = study.transmit(899, replace(case, capacity=64), high)
        self.assertEqual(limited, full[:2] + full[4:])
        self.assertEqual(ledger["radio_uJ"], reference["radio_uJ"])
        self.assertEqual(ledger["dropped"], 2)

    def test_frame_failure_is_shared(self):
        high = tuple((frame, site) for frame in range(6) for site in range(64))
        shared, _ = study.transmit(899, replace(study.PRIMARY, capacity=64), high)
        independent, _ = study.transmit(899, replace(study.PRIMARY, capacity=64,
                                                    link="independent"), high)
        def counts(records):
            return {sum(t == frame for _, _, t, _ in records) for frame in range(6)}
        self.assertEqual(counts(shared), {0, 64})
        self.assertTrue(counts(independent).isdisjoint({0, 64}))

    def test_credit_requires_selected_active_witness(self):
        patches = {0: (10, (0, 1))}
        alarms = [(205, "pair", [(2, 10), (3, 10)], 1),
                  (210, "pair", [(0, 9), (1, 9)], 1),
                  (225, "pair", [(2, 11), (1, 11)], 1),
                  (245, "pair", [(0, 12), (1, 12)], 1)]
        score, hits = study.score(patches, alarms)
        self.assertEqual(hits, {0: 25})
        self.assertEqual(score["unmatched"], 3)
        self.assertEqual(score["errors"], 3)

    def test_same_immutable_receipts_for_all_rules(self):
        with patch.object(study.decisions, "decide", wraps=study.decisions.decide) as decide:
            study.simulate(899, study.PRIMARY)
        self.assertEqual([call.args[1] for call in decide.call_args_list],
                         ["pair", "triple", "adaptive"])
        first = decide.call_args_list[0].args[0]
        self.assertIsInstance(first, tuple)
        self.assertTrue(all(call.args[0] is first for call in decide.call_args_list))

    def test_panel_rejections(self):
        patches, high = study.generate(899, study.PRIMARY)
        for case in study.PANEL:
            calendar, flags = study.generate(899, case)
            self.assertEqual(calendar, patches)
            if case.bias == "separated":
                self.assertEqual(flags, high)
        rows = [dict(seed=seed, case=case.name, calendar="same", flags=case.bias)
                for seed in study.SEEDS for case in study.PANEL]
        with self.assertRaisesRegex(ValueError, "incomplete"):
            study.summarize(rows[:-1], {})
        rows[0]["flags"] = "changed"
        with self.assertRaisesRegex(ValueError, "unpaired high flags"):
            study.summarize(rows, {})
        rows[0]["calendar"] = "changed"
        with self.assertRaisesRegex(ValueError, "unpaired calendar"):
            study.summarize(rows, {})

    def test_constant_contrast(self):
        rows = [dict(adaptive_errors=3, pair_errors=5)] * 40
        self.assertEqual(study.contrast(rows, "pair"),
                         dict(mean=-2, halfWidth=None, lower=None, upper=None))


if __name__ == "__main__":
    unittest.main()
