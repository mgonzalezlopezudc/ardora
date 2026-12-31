"""Protect the distinction between catalog associations and direct observations."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from campaign import CAMPAIGN, HERE, export, records, register
from support import DIRECTORY, index, reports


class SupportTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.observations = records(CAMPAIGN / 'observations.csv')
        cls.rows = list(register(cls.observations))
        cls.tables = reports(cls.rows, cls.observations)

    def test_feature_inventory_and_mapping(self):
        expected = {r['feature'] for r in records(HERE / 'catalog-coverage.csv')}
        self.assertCountEqual([r['feature'] for r in self.tables['features.csv']], expected)
        self.assertCountEqual([(r['decision'], r['feature']) for r in self.tables['mapping.csv']],
                              [(r['id'], f) for r in self.rows for f in r['features'].split()])
        self.assertEqual({r['decision'] for r in self.tables['evidence.csv']},
                         {key for obs in self.observations for key in obs['decisions'].split()})

    def test_shared_statement_does_not_transfer_evidence(self):
        rows = [r for r in self.tables['mapping.csv'] if r['decision'] == 'I2C-003']
        self.assertEqual({r['feature'] for r in rows if 'M13716-MODES' in r['statements'].split()},
                         {'AIS-F-AUTONOMOUS', 'AIS-F-CONTROL', 'AIS-F-SILENT'})
        obs = [r for r in self.tables['evidence.csv'] if r['decision'] == 'I2C-003'
               and r['check'] == 'AIS-C-AUTONOMOUS']
        self.assertEqual({r['feature'] for r in obs}, {'AIS-F-AUTONOMOUS'})

    def test_priority_does_not_create_catalog_link(self):
        actions = {r['id']: r for r in self.tables['actions.csv']}
        self.assertEqual(actions['BP5-017']['area'], 'BP-F-FORWARD')
        self.assertFalse(actions['BP5-017']['features'])
        self.assertEqual(actions['BP5-017']['campaign_verdict'], 'conditional')
        self.assertNotIn('I2C-003', actions)
        for action in actions.values():
            if action['dependency']:
                self.assertTrue(action['next_check'], action['id'])

    def test_unknown_procedure_cannot_disappear(self):
        obs = dict(self.observations[0], check='unknown')
        with self.assertRaisesRegex(ValueError, 'Expected one feature'):
            reports(self.rows, [obs])

    def test_reject_incomplete_or_duplicate_inventory(self):
        row = dict(feature='one')
        for rows in ([], [row, row], [dict(feature='other')]):
            with self.assertRaises(ValueError):
                index(rows, 'feature', {'one'})

    def test_missing_implementation_file(self):
        with TemporaryDirectory() as tmp:
            for name in ('radio.csv', 'underwater.csv', 'dtn.csv'):
                rows = records(DIRECTORY / name)
                if name == 'radio.csv':
                    rows[0]['sources'] = 'src/ardora/missing.cc'
                export(Path(tmp) / name, rows)
            with self.assertRaisesRegex(ValueError, 'Invalid source'):
                reports(self.rows, self.observations, Path(tmp))
