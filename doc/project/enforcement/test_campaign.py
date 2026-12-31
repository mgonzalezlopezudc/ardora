"""Public checks for the decision register and its evidence boundaries."""
from pathlib import Path
import tempfile
import unittest

from campaign import (CAMPAIGN, HERE, TLS_CASES, TLS_PAIR, TLS_PEER, check_tls_results, conditional_profiles,
                      fingerprints, records, register, replay, selected_runs, validate)
from campaign_controls import (BASEBAND_AND_BP_CONTROLS, BURST_AND_CANCELLATION_CONTROLS, FORWARDING_CONTROLS,
                               ROOT, TRANSFER_CONTROLS, WRITER_CONTROLS)
from check_inventory import decision_files


class CampaignTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.observations = records(CAMPAIGN / 'observations.csv')

    def test_fixture_versions(self):
        self.assertEqual(fingerprints(self.observations), (CAMPAIGN / 'inputs.sha256').read_text())

    def test_transfer_control_sites(self):
        fixtures = {row['fixture'] for row in self.observations}
        controls = (TRANSFER_CONTROLS + FORWARDING_CONTROLS + WRITER_CONTROLS + BASEBAND_AND_BP_CONTROLS
                    + BURST_AND_CANCELLATION_CONTROLS)
        for name, original, replacement, diagnostic in controls:
            with self.subTest(fixture=name, replacement=replacement):
                path = f'tests/protocol/{name}.test'
                self.assertIn(path, fixtures)
                self.assertEqual((ROOT / path).read_text().count(original), 1)
                self.assertNotEqual(original, replacement)
                self.assertTrue(diagnostic.strip())

    def test_native_scenario_and_validator_inputs(self):
        manifest = fingerprints(self.observations)
        for dependency in ('tests/check-configurations.py', 'tests/protocol/vdes/check-random-access.py',
                           'tests/protocol/vdes/check-uncoordinated-sharing.py',
                           'tests/protocol/vdes/fixture/AsmDeliveryFixture.ned'):
            self.assertIn('  ' + dependency + '\n', manifest)

    def test_tls_driver_inputs(self):
        manifest = fingerprints([{'fixture': TLS_PEER}])
        for item in (TLS_PAIR, TLS_PEER, 'tcpcl-tls-relay.test', 'verify_tcpcl_framing.py',
                     'BundleTcpSession.test', 'BundleDeliveryProbe.h'):
            self.assertIn(item, manifest)

    def test_tls_driver_results(self):
        for path, names in TLS_CASES.items():
            lines = [f'debug: {case} passed' if path == TLS_PAIR else f'{case}: passed' for case in names]
            check_tls_results(path, 'debug', '\n'.join(lines))
            for corrupted in (lines[1:], lines + lines[:1], lines[::-1], ['unexpected: passed']):
                with self.subTest(path=path, lines=corrupted), self.assertRaises(ValueError):
                    check_tls_results(path, 'debug', '\n'.join(corrupted))

    def test_tls_driver_requires_full_suite(self):
        for path in TLS_CASES:
            row = next(r for r in self.observations if r['fixture'] == path)
            with self.assertRaisesRegex(ValueError, 'complete TCPCL driver suite'):
                validate([dict(row, selection='0')])

    def test_implicit_sweep_is_not_run_zero(self):
        for sweep in ('*.app.variant = ${case=0..2}', 'Run statistics: total 13, successful 13'):
            with self.assertRaisesRegex(ValueError, 'explicit run selection'):
                selected_runs(sweep)
        self.assertEqual(selected_runs('seed-set = 0\nRun statistics: total 1, successful 1'), '0')
        self.assertEqual(selected_runs('%extraargs: -r 0'), '0')
        self.assertEqual(selected_runs('%extraargs: -r 0..2\n*.app.variant = ${case=0..2}'), '0–2')

    def test_checked_signal_sweeps(self):
        self.assertEqual(selected_runs('%extraargs: -r 0..4 --check-signals=true'), '0–4')
        for option in ('--check-signals=false', '--check-signals=true -r 1', '--unknown'):
            with self.subTest(option=option), self.assertRaises(ValueError):
                selected_runs('%extraargs: -r 0..4 ' + option)

    def test_source_questions(self):
        questions = records(CAMPAIGN / 'source-questions.csv')
        self.assertCountEqual([row['decision'] for row in questions],
                              [r['id'] for r in register([]) if r['force'] == 'unresolved'])
        self.assertTrue(all(row['next_check'].strip() for row in questions))

    def test_unobserved_mandatory_checks(self):
        checks = records(CAMPAIGN / 'mandatory-checks.csv')
        unobserved = {r['id']: r['next_check'] for r in register(self.observations)
                      if r['force'] == 'mandatory' and r['campaign_verdict'] in {'pending review', 'conditional'}}
        self.assertCountEqual([row['decision'] for row in checks], list(unobserved))
        for row in checks:
            self.assertTrue(row['next_check'].strip())
            self.assertEqual(row['next_check'], unobserved[row['decision']])

    def test_partial_and_excluded_decisions(self):
        rows = list(register(self.observations))
        partial = {r['id']: r['next_check'] for r in rows
                   if r['force'] == 'mandatory' and r['campaign_verdict'] == 'partial'}
        plan = records(CAMPAIGN / 'partial-checks.csv')
        self.assertCountEqual([r['decision'] for r in plan], list(partial))
        for r in plan:
            self.assertTrue(r['next_check'].strip())
            self.assertEqual(partial[r['decision']], r['next_check'])
        outside = {r['id']: r['next_check'] for r in rows if r['campaign_verdict'] == 'outside profile'}
        groups = records(CAMPAIGN / 'exclusions.csv')
        self.assertCountEqual([k for group in groups for k in group['decisions'].split()], list(outside))
        for group in groups:
            self.assertTrue(group['area'].strip() and group['revisit_when'].strip() and group['decisions'].split())
            for key in group['decisions'].split():
                self.assertEqual(outside[key], group['revisit_when'])

    def test_conditional_profiles(self):
        rows = {r['id']: r for r in register(self.observations) if r['campaign_verdict'] == 'conditional'}
        profiles = conditional_profiles(register(self.observations))
        self.assertCountEqual([key for group in profiles for key in group['decisions'].split()], list(rows))
        for group in profiles:
            keys = group['decisions'].split()
            self.assertTrue(group['basis'])
            self.assertEqual(group['total'], len(keys))
            self.assertEqual(group['total'], sum(group[k] for k in ('mandatory', 'recommended', 'permitted', 'definitions')))
            self.assertEqual(group['mandatory_ids'].split(), [k for k in keys if rows[k]['force'] == 'mandatory'])
            for key in keys:
                self.assertEqual((group['source'], group['basis']), (rows[key]['source'], rows[key]['basis']))

    def test_trace(self):
        validate(self.observations)
        rows = list(register(self.observations))
        self.assertCountEqual([row['id'] for row in rows],
                              [d['id'] for p in decision_files(HERE.parent) for d in records(p)])
        tested = {k for r in self.observations for k in r['decisions'].split()}
        self.assertEqual(tested, {r['id'] for r in rows if r['observations']})
        self.assertTrue(all(r['features'] and r['related_checks'] for r in rows if r['observations']))
        self.assertFalse(any(r['campaign_verdict'] == 'verified' for r in register([])))

    def test_reject_broken_paths(self):
        first = self.observations[0]
        for field, value in [('selection', '0–500'), ('statement', 'M13716-STATIC'),
                             ('check', 'AIS-C-WIRE'), ('fixture', 'missing.test'),
                             ('fixture', 'tests/unit/JanusApplicationBits_1.test'),
                             ('scope', ' '), ('verdict', 'mapped'), ('decisions', 'I1-001'),
                             ('decisions', ''), ('decisions', first['decisions'] * 2)]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate([{**first, field: value}])
        with self.assertRaises(ValueError):
            validate([first, first])

    def test_replay_preserves_previous_results(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            for mode in ('debug', 'release'):
                (directory / (mode + '.csv')).write_text('pass')
            with self.assertRaises(FileExistsError):
                replay(['absent.test'], directory, 2)
            self.assertEqual(len(list(directory.glob('*.csv'))), 2)
