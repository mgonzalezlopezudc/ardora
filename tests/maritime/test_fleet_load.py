# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check that the performance comparison cannot trade away work."""
from copy import deepcopy
import unittest

from fleet_load import compare, summarize, verify


def report(samples=(1.03, 1, 0.97, 1, 1.01)):
    return dict(workload=dict(seed=0, mode='release'), samples={'4-1-2': [
        dict(elapsed_s=x, cpu_s=0.8, rss_kib=100, events=66, stored_per_sender_B=272) for x in samples]})


class LoadTest(unittest.TestCase):
    def test_jitter_and_single_outlier(self):
        self.assertEqual(compare(report([1, 1.01, 1.02, 1.01, 3]), report()), [])

    def test_persistent_slowdown(self):
        recent = report([1.3, 1.4, 1.3, 1.2, 1.3])
        self.assertEqual([x['metric'] for x in compare(recent, report())], ['elapsed_s'])

    def test_incompatible_inputs(self):
        for key in ('mode', 'seed'):
            changed = report()
            changed['workload'][key] = 'different'
            with self.assertRaisesRegex(ValueError, 'differ'):
                compare(changed, report())

    def test_incomplete_or_changed_work(self):
        original = report()
        changed = deepcopy(original)
        del changed['samples']['4-1-2']
        with self.assertRaisesRegex(ValueError, 'grid'):
            compare(changed, original)
        for key in ('events', 'stored_per_sender_B'):
            changed = report()
            for row in changed['samples']['4-1-2']:
                row[key] -= 1
            with self.assertRaisesRegex(ValueError, key):
                compare(changed, original)
        with self.assertRaisesRegex(ValueError, 'three'):
            summarize([])

    def test_endpoint_observations(self):
        values = {
            'vessel': {'agent accepted': 2, 'agent udpSubmitted': 2, 'agent peakStoredBytes': 136,
                       'endpoint plannedSymbols': 2},
            'shore': {'agent delivered': 2, 'endpoint recoveredRecords': 1,
                      'endpoint reconstructedBytes': 8, 'endpoint record0ReceivedMask': 3},
        }
        data = '\n'.join(f'scalar FleetLoad.{side}[0].app[0].{key} {count}'
                         for side, fields in values.items() for key, count in fields.items())
        self.assertEqual(verify(data, 1, 1), 136)
        for field in ('recoveredRecords 1', 'accepted 2', 'udpSubmitted 2', 'record0ReceivedMask 3'):
            with self.assertRaises(ValueError):
                verify(data.replace(field, field[:-1] + '0'), 1, 1)
        with self.assertRaisesRegex(ValueError, 'host'):
            verify(data, 2, 1)

    def test_archived_comparison(self):
        import json
        from pathlib import Path
        folder = Path(__file__).resolve().parents[2] / 'audit/performance/fleet'
        previous = json.loads((folder / 'baseline.json').read_text())
        current = json.loads((folder / 'integrated.json').read_text())
        self.assertEqual(len(current['samples']), 8)
        for record in (previous, current):
            for case, samples in record['samples'].items():
                self.assertEqual(len(samples), record['workload']['repeat'])
                self.assertEqual(summarize(samples), record['summary'][case])
        self.assertEqual(compare(current, previous), current['alerts'])
        repeats = json.loads((folder / 'alternating.json').read_text())
        for name, run in (('baseline', previous), ('integrated', current)):
            paired = repeats[name]
            self.assertEqual(paired['library'], run['library'])
            self.assertEqual(set(paired['samples']), {a['case'] for a in current['alerts']})
            for case, samples in paired['samples'].items():
                self.assertEqual(len(samples), 6)
                self.assertEqual(summarize(samples), paired['summary'][case])
                for metric in ('events', 'stored_per_sender_B'):
                    self.assertEqual(paired['summary'][case][metric], run['summary'][case][metric])
