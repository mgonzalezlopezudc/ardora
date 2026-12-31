"""Check the direct requirements review without requiring a simulator or private archive."""
from collections import Counter
import unittest

from check_inventory import HERE, records

AUDIT = HERE.parents[2] / 'audit/direct-requirements'


class DirectRequirementsTest(unittest.TestCase):
    def test_scope_and_evidence(self):
        # The historical review remains fixed as the live queue is reconciled.
        queue = {(row['protocol'], key): row['status'] for row in records(HERE / 'applicability.csv')
                 for key in row['decisions'].split()}
        linked = {r['decision'] for r in records(HERE / 'catalog-links.csv')}
        review = records(AUDIT / 'assessment.csv')
        actual = [(row['protocol'], key) for row in review for key in row['decisions'].split()]
        self.assertEqual(len(actual), len(set(actual)))
        exclusions = set()
        followup = records(AUDIT.parent / 'campaign/ais-follow-up.csv')
        self.assertEqual(len(followup), 128)
        self.assertEqual(len({r['decision'] for r in followup}), len(followup))
        edges = {(r['decision'], r['statement']) for r in records(HERE / 'catalog-links.csv')}
        for key in ('BP4-086', 'BP4-087'):
            self.assertIn((key, 'RFC9171-FORWARD'), edges)
        for row in followup:
            key = row['decision']
            self.assertIn(('ais', key), actual)
            self.assertTrue(row['scope'].strip() and row['next_check'].strip())
            if row['statement'] == 'outside':
                exclusions.add(('ais', key))
            else:
                self.assertIn((key, row['statement']), edges)
        self.assertEqual({pair for pair in actual if pair[1] not in linked}, exclusions)
        for pair in exclusions:
            self.assertEqual(queue[pair], 'outside')
        self.assertEqual(Counter(protocol for protocol, _ in actual),
                         {'ais': 220, 'bpv7': 52, 'janus': 18})
        runs = records(AUDIT / 'runs.csv')
        tested = {r['fixture'] for r in runs}
        probe = 'doc/project/audit/direct-requirements/BroadcastOrder.test'
        self.assertEqual(len(tested), 11)
        self.assertEqual([r['runs'] for r in runs if r['fixture'] == probe], ['0', '1'])
        self.assertEqual(len(runs), 12)
        cited = set()
        pins = {line.split()[1] for line in (AUDIT / 'inputs.sha256').read_text().splitlines()}
        for run in runs:
            self.assertRegex(run['sha256'], r'^[0-9a-f]{64}$')
            self.assertRegex(run['runs'], r'^(0(-[1-9][0-9]*)?|1)$')
            outcome = 'fail' if (run['fixture'], run['runs']) == (probe, '1') else 'pass'
            self.assertEqual((run['debug'], run['release']), (outcome, outcome))
        for row in review:
            with self.subTest(decisions=row['decisions']):
                for field in ('decisions', 'observation', 'next_check'):
                    self.assertTrue(row[field].strip())
                self.assertIn(row['evidence'], {'bounded', 'partial', 'static', 'boundary', 'priority-gap'})
                self.assertEqual(bool(row['assertion']), row['evidence'] in {'bounded', 'partial', 'priority-gap'})
                for field in ('implementation', 'assertion'):
                    if not row[field]:
                        continue
                    path, line = row[field].rsplit(':', 1)
                    self.assertGreater(int(line), 0)
                    if field == 'implementation':
                        self.assertIn(path, pins)
                    else:
                        if path == 'tests/protocol/ais/ClassAReportingProbe.h':
                            self.assertIn(path, pins)
                            path = 'tests/protocol/ais/M13716AisClassAEntry.test'
                        cited.add(path)
        self.assertEqual(cited, tested)
