"""Check the candidate join and keep its evidence separate from campaign observations."""
from collections import Counter
import json
import unittest

from campaign import AUDIT, CAMPAIGN, HERE, records, register
from surface_review import PROTOCOLS, review_rows


class SurfaceReviewTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.observations = records(CAMPAIGN / 'observations.csv')
        cls.rows = list(review_rows(cls.observations))

    def test_exact_pending_cohort(self):
        expected = [r['id'] for r in register(self.observations)
                    if r['source'] in PROTOCOLS and r['disposition'] == 'mapped'
                    and r['campaign_verdict'] == 'pending review']
        self.assertCountEqual([row['decision'] for row in self.rows], expected)
        self.assertTrue(all(not row['direct_observations'] for row in self.rows))
        self.assertTrue(all(row['production_candidate_count'] for row in self.rows))
        self.assertTrue(all(row['fixture_candidate_count'] for row in self.rows))

    def test_candidate_edges_keep_procedure_and_run_selection(self):
        linked = {(r['statement'], r['feature'], check, r['protocol'])
                  for r in records(HERE / 'catalog-coverage.csv') for check in r['related_checks'].split()}
        ledger = {(r['protocol'], r['check'], r['fixture'], r['runs'])
                  for r in records(AUDIT / 'check-fixtures.csv')}
        checked = Counter()
        for row in self.rows:
            for path in json.loads(row['candidate_paths']):
                for check, fixtures in path['checks'].items():
                    self.assertIn((path['statement'], path['feature'], check, row['source']), linked)
                    for fixture in fixtures:
                        self.assertIn((row['source'], check, fixture['path'], fixture['runs']), ledger)
                        checked[row['source']] += 1
        self.assertEqual(set(checked), PROTOCOLS)

    def test_baseline_keeps_decision_with_new_direct_result(self):
        existing = next(row for row in self.observations if row['statement'] == 'M13716-UTC'
                        and 'A7E-332' in row['decisions'].split())
        baseline = [row for row in self.observations if row is not existing]
        results = {row['decision']: row for row in review_rows(self.observations, baseline)}
        result = results['A7E-332']
        self.assertEqual(result['baseline_verdict'], 'pending review')
        self.assertEqual(result['campaign_verdict'], existing['verdict'])
        self.assertIn(existing['fixture'], result['direct_observations'])
