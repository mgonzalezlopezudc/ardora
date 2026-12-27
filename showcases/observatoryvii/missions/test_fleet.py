# SPDX-License-Identifier: LGPL-3.0-or-later
import math
import unittest
from fleet import distance, run

class FleetTests(unittest.TestCase):
    def test_loss_tracking_and_return(self):
        vs, tasks, log = run()
        byid = {t.name: t for t in tasks}
        self.assertEqual([(t.name, t.status) for t in tasks], [(x, 'completed') for x in ('inspection', 'event-a', 'event-b', 'event-c')])
        self.assertEqual((byid['event-b'].owner, byid['event-b'].arrived), ('usv', 8))
        self.assertEqual((byid['event-c'].owner, byid['event-c'].arrived), ('usv', 13))
        self.assertEqual({e['reason'] for e in log if e['event'] == 'interruption'}, {'vehicle_loss', 'updated_observation'})
        self.assertTrue(all(v.returned for v in vs if not v.lost))
        self.assertTrue(next(v for v in vs if v.name == 'glider').lost)
        self.assertEqual([e['task'] for e in log if e['event'] == 'assign' and e['time'] == 2], ['event-a','event-b','event-c'])
        for v, initial in zip(vs, (500,300,700)):
            self.assertGreaterEqual(v.energy, 0)
            self.assertAlmostEqual(initial-v.energy, v.propulsion+v.maneuver)

    def test_received_time_and_fixed_control(self):
        _, base, _ = run(loss=False)
        self.assertEqual(next(t for t in base if t.name == 'event-b').owner, 'glider')
        _, delayed, log = run(delayed=True)
        self.assertEqual(next(t for t in delayed if t.name == 'event-a').arrived, 22)
        self.assertFalse(any(e['event'] == 'assign' and e['task'] == 'event-a' and e['time'] < 12 for e in log))
        self.assertEqual(next(t for t in delayed if t.name == 'event-b').owner, 'auv')

    def test_contacts_and_uncertainty(self):
        _, _, log = run()
        centers = {'west': (2.,0.), 'east': (8.,0.)}
        handovers = [e for e in log if e['event'] == 'handover' and e['gateway']]
        self.assertTrue(any(e['previous'] == 'west' and e['gateway'] == 'east' for e in handovers))
        self.assertTrue(any(e['event'] == 'rendezvous' for e in log))
        for e in handovers:
            self.assertLessEqual(distance(e['position'], centers[e['gateway']]) + .25, 4 + 1e-9)
        _, tasks, _ = run(error=20)
        self.assertEqual(sum(t.status == 'pending' for t in tasks), 3)

    def test_timing_and_identity(self):
        vs, ts, log = run()
        active = {}
        received = {}
        speeds = {v.name:v.speed for v in vs}
        for e in log:
            if e['event'] == 'observation_received':
                received[e['task']] = e['time']
            elif e['event'] == 'assign':
                self.assertIn(e['task'], received)
                self.assertGreaterEqual(e['time'], received[e['task']])
                self.assertNotIn(e['task'], active)
                self.assertNotIn(e['vehicle'], [a['vehicle'] for a in active.values()])
                active[e['task']] = e
            elif e['event'] in ('interruption', 'arrive_task'):
                start = active.pop(e['task'])
                self.assertEqual(e['vehicle'], start['vehicle'])
                if e['event'] == 'arrive_task':
                    self.assertGreaterEqual(e['time']-start['time']+1e-9, distance(start['position'],e['position'])/speeds[e['vehicle']])
        self.assertFalse(active)

if __name__ == '__main__':
    unittest.main()
