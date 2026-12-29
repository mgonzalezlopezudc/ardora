# SPDX-License-Identifier: LGPL-3.0-or-later
"""Regressions for offer identity, missing receipts and route alignment."""
from pathlib import Path
import unittest
from unittest.mock import patch

import replay


class ReplayTest(unittest.TestCase):
    def setUp(self):
        self.tables = {key: replay.read(replay.INPUT / f'{key}.csv') for key in ('summary', 'choices', 'packets')}
        self.tables = {key: [row for row in rows if row['scenario'] in replay.SCENARIOS] for key, rows in self.tables.items()}
        self.packet = next(p for p in self.tables['packets'] if p['scenario'] == 'CoastRestore'
                           and p['policy'] == 'existing' and p['site'] == '17' and p['scan'] == '0')

    def validate(self):
        with patch.object(replay, 'read', side_effect=lambda path: self.tables[path.stem]):
            return replay.collect(Path('.'))

    def test_matched_warning(self):
        runs = self.validate()
        self.assertIsNone(runs['NoCoast']['coast']['warning'])
        self.assertLess(runs['CoastRestore']['coast']['warning'], runs['CoastRestore']['existing']['warning'])

    def test_missing_receipt(self):
        self.packet['receipt_ps'] = ''
        self.packet['outcome'] = 'contact_expiry'
        with self.assertRaisesRegex(ValueError, 'Warning time changed'):
            self.validate()

    def test_wrong_service(self):
        self.packet['bearer'] = 'sat'
        with self.assertRaisesRegex(ValueError, 'Path differs'):
            self.validate()

    def test_duplicate_identity(self):
        self.packet['scan'] = '1'
        with self.assertRaises(ValueError):
            self.validate()

    def test_decision_clock(self):
        self.tables['choices'][0]['deadline_ps'] = '0'
        with self.assertRaisesRegex(ValueError, 'deadline'):
            self.validate()

    def test_unmatched_decision(self):
        self.tables['choices'].append(dict(self.tables['choices'][0], source='98'))
        with self.assertRaisesRegex(ValueError, 'Unknown decision source'):
            self.validate()
