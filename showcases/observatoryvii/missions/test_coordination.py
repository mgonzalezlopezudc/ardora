# SPDX-License-Identifier: LGPL-3.0-or-later
import itertools
import math
import unittest
from coordination import locate, localization, ranges, rendezvous

class CoordinationTests(unittest.TestCase):
    def test_bounded_range_errors(self):
        truth=(4.,3.)
        for bias in itertools.product((-.1, 0., .1), repeat=3):
            estimate, radius=locate(ranges(truth,bias), .1)
            self.assertLessEqual(math.dist(estimate, truth),radius+1e-12)
        with self.assertRaises(ValueError):
            locate([1,2], .1)
        with self.assertRaises(ValueError):
            locate([.05,2,3], .1)

    def test_publication_boundary(self):
        early, late = localization(), localization(delay=3)
        self.assertEqual((early['action'],late['action']),('investigate','hold'))
        self.assertLessEqual(early['actual_error'],early['radius'])
        self.assertEqual(early['estimate'],late['estimate'])

    def test_rendezvous_and_handover(self):
        outcome=rendezvous()
        self.assertEqual(outcome['transferred_minutes'],2)
        self.assertEqual((outcome['collector_position'],outcome['gateway_position']),((0,0.),(8,0.)))
        self.assertEqual((outcome['collector_cost'],outcome['gateway_cost']),(56.,40.))
        for event in outcome['trace']:
            if event['event']=='handover':
                point=event['collector_position']
                center=(0.,0.) if event['gateway']=='west' else event['east_position']
                self.assertLessEqual(math.dist(point,center),3.)
            if event['event']=='transfer_minute':
                self.assertLessEqual(math.dist(event['collector_position'],event['gateway_position']),.01)
                self.assertIn(event['time'],(4,5))
        self.assertEqual(rendezvous(late=True)['transferred_minutes'],0)
        self.assertFalse(rendezvous(collector_energy=55)['admitted'])
        self.assertFalse(rendezvous(gateway_energy=39)['admitted'])
        self.assertTrue(rendezvous(collector_energy=56,gateway_energy=40)['admitted'])

if __name__ == '__main__':
    unittest.main()
