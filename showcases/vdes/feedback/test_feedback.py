"""Recompute the reported frontier and challenge its policy controls."""
import csv
from pathlib import Path
import tempfile
import unittest

import analyze
from frontier import render


class FeedbackTest(unittest.TestCase):
    def test_paired_results(self):
        report = analyze.ROOT / "audit/coexistence/uncertainty"
        rows = []
        with (report / "trials.csv").open() as stream:
            for record in csv.DictReader(stream):
                rows.append({k: v if k in ("link", "policy") else float(v) if k == "delay_s" else int(v)
                             for k, v in record.items()})
        with self.assertRaisesRegex(ValueError, "duplicate paired arm"):
            analyze.summarize(rows[:-1] + [rows[0]])
        data = analyze.summarize(rows)
        forecast = data["pooled"]["predictive"]
        self.assertEqual(forecast["missing"], forecast["unmonitored"])
        with tempfile.TemporaryDirectory() as work:
            table = Path(work) / "frontier.csv"
            analyze.write_frontier(data, table)
            self.assertEqual(table.read_bytes(), (report / table.name).read_bytes())
            self.assertEqual(render(table), (report / "frontier.svg").read_text())

    def test_overtaken_veto(self):
        history = {0: [(20, 20, 200e-15, "1"), (25, 10, 100e-15, "1")]}
        self.assertEqual(analyze.decision_oracle(history, 1, "feedback", 24), "strong")
        self.assertEqual(analyze.decision_oracle(history, 1, "feedback", 25), "weak")
        self.assertEqual(analyze.decision_oracle(history, 1, "feedback", 70), "strong")
        self.assertEqual(analyze.decision_oracle(history, 1, "feedback", 80), "stale")

    def test_declining_power(self):
        history = {0: [(10, 10, 250e-15, "1"), (20, 20, 150e-15, "1")]}
        self.assertEqual(analyze.decision_oracle(history, 1, "feedback", 20), "strong")
        self.assertEqual(analyze.decision_oracle(history, 1, "predictive", 20), "forecastRisk")
