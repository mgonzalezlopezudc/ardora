# SPDX-License-Identifier: LGPL-3.0-or-later
"""Controls for matched targets, partitioning and geometry in transfer tests."""

import csv
from dataclasses import replace
import io
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from audit.ocean.deployment import acoustic_transfer as transfer

HERE = Path(__file__).resolve().parent


def row(campaign, topology, counts, *, sender=1, receiver=2, band=0):
    return transfer.Counts(campaign, topology, sender, receiver, 0, 180, 30, band, counts)


class BlockedTransferTest(unittest.TestCase):
    def test_pooled_direction_range_and_previous_state(self):
        donor = [row("donor", 1, (4, 0, 1, 15)), row("donor", 1, (14, 1, 0, 5), sender=2, receiver=1, band=1)]
        fit = transfer.fit_forecasts(donor)
        self.assertEqual(fit.pooled, 21 / 40)
        self.assertEqual(fit.link["donor", 1, 2], (15 + 20 * fit.pooled) / 40)
        self.assertEqual(fit.link["donor", 2, 1], (6 + 20 * fit.pooled) / 40)
        self.assertEqual(fit.previous_state, ((1 + 20 * fit.pooled) / 39, (20 + 20 * fit.pooled) / 41))
        unfamiliar = row("other", 1, (1, 0, 0, 0))
        prediction = fit.predictions(unfamiliar)
        self.assertEqual(prediction["directed_link"], prediction["pooled"])
        self.assertNotEqual(prediction["separation"], prediction["pooled"])
        unseen_both = fit.predictions(replace(unfamiliar, range_band=2))
        self.assertEqual(unseen_both["separation"], prediction["pooled"])
        self.assertEqual(unseen_both["separation_and_state"], prediction["previous_state"])

    def test_holdout_mutation_does_not_change_frozen_fit(self):
        rows = [row("lake", 1, (100, 1, 1, 18)), row("lake", 2, (50, 20, 20, 30)),
                row("sea", 1, (119, 1, 0, 0)), row("sea", 2, (120, 0, 0, 0))]
        baseline = {label: (donor, holdout) for label, donor, holdout in transfer.partitions(rows)}
        for label, (donor, holdout) in baseline.items():
            with self.subTest(fold=label):
                self.assertFalse(set(donor) & set(holdout))
                if label.startswith("campaign/"):
                    self.assertFalse({row.campaign for row in donor} & {row.campaign for row in holdout})
                else:
                    self.assertFalse({row.topology for row in donor} & {row.topology for row in holdout})
                changed = [replace(record, counts=(0, 0, 0, 120)) if record in holdout else record for record in rows]
                check = {label: (donor, holdout) for label, donor, holdout in transfer.partitions(changed)}
                self.assertEqual(transfer.fit_forecasts(check[label][0]), transfer.fit_forecasts(donor))
                self.assertEqual(transfer.score(check[label][1], transfer.fit_forecasts(donor))["available_targets"], 240 if len(holdout) == 2 else 120)

    def test_available_targets_are_scored_separately(self):
        training = [row("donor", 1, (90, 0, 0, 30))]
        fit = transfer.fit_forecasts(training)
        target = row("target", 1, (117, 2, 1, 0))
        score = transfer.score([target], fit)
        self.assertEqual(score["brier"]["pooled"], (118 * 0.25**2 + 2 * 0.75**2) / 120)
        self.assertEqual(score["available_brier"]["pooled"], 0.75**2)
        self.assertEqual(score["available_brier"]["always_down"], 1)
        self.assertIsNone(transfer.score([replace(target, counts=(120, 0, 0, 0))], fit)["available_brier"]["pooled"])

    def test_rejects_missing_block_duplicate_denominator_and_target_drift(self):
        lines = list(csv.reader(io.StringIO((HERE / "transfer-pairs.csv").read_text())))
        bad_count = lines[1][:]
        bad_count[8] = str(int(bad_count[8]) + 1)
        bad_target = lines[1][:]
        bad_target[8] = str(int(bad_target[8]) - 1)
        bad_target[9] = str(int(bad_target[9]) + 1)
        with TemporaryDirectory() as work:
            path = Path(work) / "transfer.csv"
            for rows in (lines[:-1], [*lines, lines[1]], [lines[0], bad_count, *lines[2:]],
                         [lines[0], bad_target, *lines[2:]]):
                with path.open("w", newline="") as stream:
                    csv.writer(stream).writerows(rows)
                with self.assertRaises(ValueError):
                    transfer.read_pairs(path)

    def test_report_and_link_block_replay(self):
        measured = transfer.read_pairs(HERE / "transfer-pairs.csv")
        report, details = transfer.evaluate(measured, include_blocks=True)
        self.assertEqual(json.loads(json.dumps(report)), json.loads((HERE / "transfer-results.json").read_text()))
        stream = io.StringIO(newline="")
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(transfer.SCORE_FIELDS)
        writer.writerows(details)
        self.assertEqual(stream.getvalue(), (HERE / "transfer-link-blocks.csv").read_text())
        self.assertEqual(len(report["folds"]), 10)
        for fold in report["folds"].values():
            self.assertEqual(len({(item["holdout"]["pairs"], item["holdout"]["available_targets"])
                                  for item in fold["ages"].values()}), 1)
        primary = report["folds"]["campaign/sesimbra"]["ages"][30]["holdout"]
        self.assertEqual((primary["pairs"], primary["available_targets"], primary["up_after_up"]), (23760, 127, 2))
        self.assertEqual(primary["unseen_link_pairs"], primary["pairs"])
        self.assertEqual(primary["brier"]["directed_link"], primary["brier"]["pooled"])

    def test_group_by_issue_time_and_keep_the_same_target_epochs(self):
        try:
            import numpy as np
        except ImportError:
            self.skipTest("raw extraction control needs NumPy")
        adjacency = np.tile([[0, 1], [0, 0]], (181, 1, 1))
        technology = np.ones((181, 2, 1), dtype=int)
        availability = np.zeros((181, 2, 2, 1), dtype=int)
        availability[59:61, 0, 1, 0] = 1
        availability[180, 0, 1, 0] = 1
        availability[:, 1, 0, 0] = 1
        ranges = np.full((181, 2, 2), 99.0)
        ranges[59:, :, :] = 100.0
        with patch.dict(transfer.local.LINK_COUNTS, {"control": (1,)}):
            records = list(transfer.count_pairs("control", 1, availability, adjacency, technology, ranges))
        self.assertEqual({record.link for record in records}, {("control", 1, 2)})
        self.assertEqual({record.block for record in records}, {(0, 180)})
        expected = {1: {1: (118, 0, 1, 1)}, 60: {0: (58, 1, 0, 0), 1: (59, 0, 2, 0)}}
        for lag, by_band in expected.items():
            self.assertEqual({record.range_band: record.counts for record in records if record.lag_s == lag}, by_band)

    def test_coordinate_units_and_distances_are_explicit(self):
        try:
            import numpy as np
        except ImportError:
            self.skipTest("geometry control needs NumPy")
        projected = np.array([[[511_000, 4_234_000, 10], [511_003, 4_234_004, 99]]])
        geographic = np.array([[[13.7, 52.9, 0], [13.7, 52.901, 0]]])
        self.assertEqual(transfer.horizontal_ranges_m("sesimbra", projected)[0, 0, 1], 5)
        # A meridian central-angle difference of one millidegree.
        self.assertAlmostEqual(transfer.horizontal_ranges_m("werbellin", geographic)[0, 0, 1], 111.19508, places=5)
        for campaign, wrong_data in (("werbellin", projected), ("sesimbra", geographic)):
            with self.assertRaises(ValueError):
                transfer.horizontal_ranges_m(campaign, wrong_data)


if __name__ == "__main__":
    unittest.main()
