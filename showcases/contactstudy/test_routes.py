# SPDX-License-Identifier: LGPL-3.0-or-later
"""Boundary and accounting controls for the scaled contact study."""
from dataclasses import replace
import json
import unittest

import routes


class RouteTest(unittest.TestCase):
    def setUp(self):
        self.offer = routes.Offer(42, 0, 0, 50, 300, True, True, True, False, False)
        self.delay = dict(ter=.05, sat=32., dtn=34.)

    def record(self, policy="energy", **changes):
        return routes.record(1, replace(self.offer, **changes), 1, policy, 240, self.delay)

    def test_deadline(self):
        self.assertEqual(self.record(lifetime_s=37)["route"], "dtn")
        self.assertEqual(self.record(lifetime_s=36)["route"], "sat")
        self.assertEqual(self.record(lifetime_s=34)["route"], "ter")
        self.assertEqual(self.record("dtn", lifetime_s=36)["outcome"], "expired")
        self.assertNotIn("collected_s", self.record("dtn", lifetime_s=8))

    def test_information_boundary(self):
        on_time = self.record()
        cancelled = self.record(cancellation=True)
        self.assertEqual(on_time["route"], cancelled["route"])
        self.assertEqual(cancelled["outcome"], "cancelled")
        self.assertIsNone(cancelled["received_s"])
        self.assertEqual(self.record(planned_late=True)["route"], "sat")

    def test_reserve(self):
        ready = list(self.delay)
        self.assertIsNone(routes.choose("hybrid", ready, self.delay, 49, 30))
        self.assertEqual(routes.choose("hybrid", ready, self.delay, 49, 31), "dtn")
        self.assertEqual(routes.choose("hybrid", ready, self.delay, 7, 30), "ter")
        self.assertIsNone(routes.choose("hybrid", ready, self.delay, 7, 29))

    def test_acoustic(self):
        far = replace(self.offer, distance_m=1500)
        self.assertEqual(routes.record(5, far, 1, "contact", 30, self.delay)["outcome"], "acoustic-loss")
        self.assertEqual(routes.record(5, far, 2, "contact", 30, self.delay)["attempts"], 2)

    def test_accounting(self):
        valid = self.record()
        self.assertEqual(routes.score([self.offer], [valid], 1, self.delay)["hits"], 1)
        for changes in (dict(seq=1), dict(received_s=12), dict(received_s=None, outcome="expired"), dict(received_s=50), dict(received_s=None),
                        dict(collected_s=0), dict(ready=[]), dict(outcome="unknown")):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                routes.score([self.offer], [dict(valid, **changes)], 1, self.delay)
        with self.assertRaises(ValueError):
            routes.score([self.offer], [valid], 0, self.delay)
        with self.assertRaises(ValueError):
            routes.score([self.offer], [], 1, self.delay)

    def test_native_mismatch(self):
        for change in (dict(bearer="sat"), dict(service_s=-1), dict(ready_mask=15), dict(receipt_s=64)):
            data = json.loads((routes.ROOT / "audit/ocean/contactstudy/controls.json").read_text())
            data["RelayTer"].update(change)
            with self.assertRaises(ValueError):
                routes.service_delays(data)

    def test_workload(self):
        records = list(routes.workload(13001))
        self.assertEqual(len(set((r.source, r.seq) for r in records)), 144)
        for source in (42, 43):
            self.assertEqual(sum(r.source == source and r.lifetime_s == 8 for r in records), 18)
