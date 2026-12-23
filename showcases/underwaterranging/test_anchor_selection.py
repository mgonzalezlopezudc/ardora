# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest

import numpy as np

from check_anchor_selection import scores


def feedback():
    names = ("estimateX", "estimateY", "estimateZ", "sigmaX", "sigmaY", "sigmaZ",
             "covXY", "covXZ", "covYZ", "rangeBiasVariance",
             "covXRangeBias", "covYRangeBias", "covZRangeBias")
    rows = np.array([[0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0],
                     [1, 2, 3, 2, 1, 3, .1, -.2, .3, .5, .2, -.1, .4]])
    return {("fusion", name): np.column_stack(([0., .25], values))
            for name, values in zip(names, rows.T, strict=True)}


class AnchorScoresTest(unittest.TestCase):
    def test_gain_per_sample_and_anchor(self):
        anchors = np.array([[0, 0, 0], [1e-9, 0, 0], [2e-9, 0, 0], [0, -2, 5]])
        with np.errstate(divide="raise", invalid="raise"):
            times, gains = scores(feedback(), anchors)
        np.testing.assert_array_equal(times, [0., .25])
        # Isotropic first estimate. Both non-coincident anchors tie.
        np.testing.assert_allclose(gains[0], [0, 0, 1 / 2.09, 1 / 2.09])

        # Compute the reduction in position variance one scalar update at a time.
        p = np.array([[4, .1, -.2, .2], [.1, 1, .3, -.1], [-.2, .3, 9, .4], [.2, -.1, .4, .5]])
        for gain, anchor in zip(gains[1], anchors, strict=True):
            delta = [1, 2, 3] - anchor
            h = np.r_[delta / np.linalg.norm(delta), 1.]
            reduction = np.outer(p @ h, p @ h) / (h @ p @ h + .3**2)
            self.assertAlmostEqual(gain, np.trace(reduction[:3, :3]), places=12)

    def test_invalid_or_misaligned_covariance(self):
        vectors = feedback()
        vectors["fusion", "covXY"][1, 1] = 3
        with self.assertRaises(AssertionError):
            scores(vectors, np.zeros((1, 3)))
        vectors = feedback()
        for (_, name), series in vectors.items():
            if not name.startswith("estimate"):
                series[:, 0] += .25
        with self.assertRaises(AssertionError):
            scores(vectors, np.zeros((1, 3)))
