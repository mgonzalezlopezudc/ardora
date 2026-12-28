import math
import unittest
from study import CASES, link, simulate

class StudyTests(unittest.TestCase):
    def test_delay_is_acoustic_only(self):
        for medium in ('optical', 'magnetic'):
            self.assertNotIn('delay_s',link(medium,4,0))
            self.assertNotIn('speed_m_s',link(medium,4,0))

    def test_medium_and_environment_controls(self):
        self.assertNotEqual(link('acoustic', 4, 0)['margin'], link('acoustic', 4, 10)['margin'])
        self.assertNotEqual(link('acoustic', 4, 10, bottom=2)['margin'], link('acoustic', 4, 10)['margin'])
        self.assertNotEqual(link('acoustic', 4, 10, ssp=2)['delay_s'], link('acoustic', 4, 10)['delay_s'])
        self.assertLess(link('optical', 1, 0, opacity=2)['margin'], link('optical', 1, 0)['margin'])
        self.assertLess(link('magnetic', .1, 0, alignment=.5)['margin'], link('magnetic', .1, 0)['margin'])
        self.assertTrue(link('optical',0,0)['delivered'])
        self.assertFalse(link('optical',2,0)['delivered'])
        self.assertTrue(link('magnetic',0,0)['delivered'])
        self.assertFalse(link('magnetic',2,0)['delivered'])
        with self.assertRaises(ValueError): link('invalid',1,0)

    def test_accounting_and_exclusivity(self):
        for config in CASES.values():
            r=simulate(config)
            self.assertAlmostEqual(sum(v['charge'] for v in r['vehicles'])+r['charge_remaining'],config.get('charge_pool',180.))
            for v in r['vehicles']:
                self.assertAlmostEqual(150+v['charge']-v['propulsion'],v['energy'])
                self.assertAlmostEqual(v['distance']*8,v['propulsion'])
                self.assertGreaterEqual(v['energy'],-1e-8)
            self.assertEqual(r['cost']['total'],25*r['service_visits']+3*r['satellite_messages'])
            owners={}; assigned={}
            for e in r['events']:
                if e['kind']=='assign':
                    self.assertNotIn(e['task'],owners); self.assertNotIn(e['vehicle'],assigned)
                    owners[e['task']]=e['vehicle']; assigned[e['vehicle']]=e['task']
                elif e['kind'] in ('release','complete'):
                    self.assertEqual(owners.pop(e['task']),e['vehicle']); self.assertEqual(assigned.pop(e['vehicle']),e['task'])
            for task in r['tasks']:
                self.assertEqual(task['status']=='assigned',task['id'] in owners)
            self.assertTrue(all(math.isfinite(x['margin']) for x in r['links']))

    def test_loss_release_and_reassignment(self):
        r=simulate(CASES['loss']); events=r['events']
        release=next(e for e in events if e['kind']=='release' and e['t']==14)
        retry=next(e for e in events if e['kind']=='assign' and e['task']==release['task'] and e['t']>=14)
        self.assertNotEqual(release['vehicle'],retry['vehicle'])
        self.assertTrue(any(e['kind']=='complete' and e['task']==retry['task'] for e in events))

    def test_sensitivity(self):
        normal=simulate(CASES['normal']); uncertain=simulate(CASES['uncertainty']); environment=simulate(CASES['environment'])
        self.assertNotEqual([t['status'] for t in normal['tasks']],[t['status'] for t in uncertain['tasks']])
        self.assertNotEqual([t['status'] for t in normal['tasks']],[t['status'] for t in environment['tasks']])
        self.assertLess(sum(v['charge'] for v in simulate(CASES['charging'])['vehicles']),sum(v['charge'] for v in normal['vehicles']))

if __name__=='__main__': unittest.main()
