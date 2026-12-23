# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest

import numpy as np

from check_fusion import replay


class FusionReplayTest(unittest.TestCase):
    def test_delayed_ranges_change_only_later_estimates(self):
        # With one anchor on the X axis through the initial position, the
        # observation is simply X + range bias. Replay this two-state model
        # separately at each tick as a reference for the batched filter.
        ticks = np.arange(6.)
        anchors = np.array([[0, 4.3, -11]])
        arrivals = np.array([1, 1.5, 2, 2, 4, 4.01, 5, 5])
        measurements = np.array([
            [1, 0, 14, 1], [2, 0, 6, 1], [0, 0, 4.7, 1], [1.5, 0, 5.6, 1],
            [0, 0, 100, 1], [0, 0, 5, 1], [-1, 0, 5, 1], [5, 0, 5, 0],
        ])
        states, covariances, diagnostics, discarded = replay(
            "RangesOnly", ticks, None, None, arrivals, measurements, anchors)

        # The 4 s age limit is inclusive. At tick 5 one range is too old,
        # one has a negative stamp and one is explicitly invalid.
        self.assertEqual(discarded, 3)
        # (first visible tick, sample stamp, value) in replay order.
        # The stamp halfway between 1 and 2 belongs to the earlier frame.
        frames = {0: [(2, 0, 4.7), (4, 0, 100)], 1: [(1, 1, 14), (2, 1.5, 5.6)], 2: [(2, 2, 6)]}
        expected = []
        for now in range(len(ticks)):
            x = np.array([5.7, 0.])
            p = np.diag([4., 1.])
            for i in range(now + 1):
                if i:
                    p += np.diag([.8**2, .005**2])
                for first, stamp, value in frames.get(i, []):
                    if first > now:
                        continue
                    residual = value - x.sum()
                    variance = p.sum() + .3**2 + (1.5 * (stamp - i))**2
                    accepted = residual**2 / variance <= 16
                    if first == now:
                        expected.append((now, accepted, residual, residual**2 / variance, now - stamp))
                    if accepted:
                        cross = p.sum(axis=1)
                        x += cross * residual / variance
                        p -= np.outer(cross, cross) / variance
            np.testing.assert_allclose(states[now, [0, 6]], x)
            self.assertAlmostEqual(covariances[now, 0, 0], p[0, 0])
        np.testing.assert_allclose(diagnostics, expected)

    def test_outlier_gate_includes_limit(self):
        # A 1 m initial distance and variance 4 + 1 + 1.25 give a
        # normalized squared innovation of exactly 16 for an 11 m range.
        anchors = np.array([[4.7, 4.3, -11]])
        stamp = np.sqrt(1.25 - .3**2) / 1.5
        for value, accepted in [(11., True), (np.nextafter(11., np.inf), False)]:
            with self.subTest(value=value):
                states, _, diagnostics, _ = replay(
                    "RangesOnly", np.array([0., 2.]), None, None, [2.],
                    [[stamp, 0, value, 1]], anchors)
                self.assertEqual(diagnostics[0][1], accepted)
                self.assertAlmostEqual(states[1, 0], 5.7 + (6.4 if accepted else 0))

    def test_empty_ranges(self):
        states, _, diagnostics, discarded = replay(
            "RangesOnly", np.arange(3.), None, None, [], [], [])
        np.testing.assert_array_equal(states[:, :3], np.tile([5.7, 4.3, -11], (3, 1)))
        self.assertEqual(diagnostics, [])
        self.assertEqual(discarded, 0)
