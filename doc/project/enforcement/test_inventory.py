"""Public checks for the source inventory, independent of the licensed archive."""
from collections import Counter
import csv
from pathlib import Path
import tempfile
import unittest

from check_inventory import (EXPECTED_OBJECTS, FIELDS, HERE, PRIMARY, catalog_index,
                             check_applicability, decision_files, decisions, mapping_reports)
from check_standards import pins


def records(name):
    with (HERE / name).open(newline='') as stream:
        return list(csv.DictReader(stream))


class InventoryTest(unittest.TestCase):
    def test_pinned_editions_without_requirements_have_scope_decisions(self):
        root = HERE.parent
        roles = {'Applicable dependency', 'Reference only', 'Excluded', 'Future target'}
        with (root / 'inventory.csv').open(newline='') as stream:
            editions = {row['path']: row for row in csv.DictReader(stream)}
        for source in root.glob('*/*/sources.csv'):
            path = source.parent.relative_to(root).as_posix()
            with self.subTest(edition=path):
                row = editions[path]
                if int(row['rows']):
                    continue
                self.assertEqual(row['interpretations'], f'{path}/interpretations.md')
                note = (root / row['interpretations']).read_text(encoding='utf-8')
                self.assertTrue(any(f'**{role}.**' in note for role in roles))

    def test_decision_editions(self):
        # ARDORA identifies the source by the file prefix. The shared register
        # identifies it by the enclosing edition. A move must preserve both.
        digests = {key: digest for key, _, _, _, digest in pins() if key != '—'}
        for path in decision_files(HERE.parent):
            with self.subTest(path=path):
                source = path.stem.split('-')[0]
                with (path.parents[1] / 'sources.csv').open(newline='') as stream:
                    self.assertIn(digests[source], {r['source_sha256'] for r in csv.DictReader(stream)})

    def test_decision_links(self):
        sections = records('sections.csv')
        spans = {(r['source'], r['kind'], r['label']): (int(r['first_page']), int(r['last_page']))
                 for r in sections}
        self.assertEqual(len(sections), len(spans))
        links, by_page, metadata = decisions(spans, decision_files(HERE.parent))
        mapping_reports(links, metadata, False)
        for r in sections:
            key = r['source'], r['kind'], r['label']
            self.assertEqual(links.get(key, []), r['decisions'].split(), key)
            if key[0] in PRIMARY and key[1] == 'clause':
                self.assertIn(key, links)
                self.assertEqual(r['status'], 'draft')
        for obj in records('objects.csv'):
            key = obj['source'], obj['clause'], int(obj['page'])
            self.assertEqual(by_page[key], obj['nearby_decisions'].split(), key)
            self.assertTrue(by_page[key], key)

    def test_catalog_links(self):
        pairs = records('catalog-links.csv')
        mapped = {r['decision'] for r in pairs}
        self.assertIn(dict(decision='I2D-011', statement='M13716-SYNC'), pairs)
        gaps = [key for row in records('mapping-gaps.csv')
                for group in ('unmapped', 'informative', 'unresolved') for key in row[group].split()]
        self.assertEqual(len(gaps), len(set(gaps)))
        self.assertFalse(mapped.intersection(gaps))
        self.assertEqual(mapped.union(gaps), {key for row in records('sections.csv')
                                              for key in row['decisions'].split()})
        coverage = {r['statement']: r for r in records('catalog-coverage.csv')}
        self.assertEqual(coverage['RFC9713-REGISTRY']['distinct_fixtures'], '1')
        self.assertEqual(coverage['RFC9173-CONTEXT']['open_checks'], 'BP-C-BPSEC')
        self.assertEqual(coverage['RFC9173-CONTEXT']['distinct_fixtures'], '2')

    def test_invalid_catalog_links(self):
        pair = dict(decision='I2D-011', statement='M13716-SYNC')
        metadata = {'I2D-011': ('ais', 'recommended'), 'V1-001': ('vdes', 'definition'),
                    'I2D-012': ('ais', 'unresolved')}
        for rows in ([], [pair, pair], [pair | {'statement': 'M13716-UNKNOWN'}],
                     [pair | {'decision': 'missing'}], [pair | {'decision': 'V1-001'}],
                     [pair | {'decision': 'I2D-012'}]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                catalog_index(rows, metadata, {'M13716-SYNC'})

    def test_applicability_partition(self):
        row = dict(protocol='janus', status='applicable', basis='Baseline coding',
                   decisions='J2-029 J2-030')
        expected = dict.fromkeys(row['decisions'].split(), 'janus')
        check_applicability([row], expected)
        for change in (dict(status='pass'), dict(basis=' '), dict(protocol='ais'),
                       dict(decisions='J2-029'), dict(decisions='J2-029 J2-030 J2-029'),
                       dict(decisions='J2-029 J2-030 J2-034')):
            with self.subTest(change=change), self.assertRaises(ValueError):
                check_applicability([row | change], expected)

    def test_source_extent(self):
        sections = records('sections.csv')
        self.assertEqual(Counter(r['source'] for r in sections
                                 if r['source'] in PRIMARY and r['kind'] == 'clause'),
                         {'ais': 369, 'vdes': 344, 'bpv7': 67, 'tcpcl': 81, 'janus': 59})
        objects = records('objects.csv')
        for key, counts in EXPECTED_OBJECTS.items():
            found = Counter(r['kind'] for r in objects if r['source'] == key)
            self.assertEqual(found, {'table': counts[0], 'figure': counts[1]})
        pages = [r['page'] for r in objects
                 if (r['source'], r['kind'], r['label']) == ('vdes', 'table', '42')]
        self.assertEqual(pages, ['83', '90'])
        self.assertEqual(Counter(r['source'] for r in records('normative.csv')), {'bpv7': 11, 'tcpcl': 16})
        cues = records('cues.csv')
        self.assertEqual(len({(r['source'], r['offset']) for r in cues}), len(cues))

    def test_bad_decisions(self):
        spans = {('ais', 'clause', 'A1'): (8, 8)}
        good = dict(zip(FIELDS, ['I1-001', 'A1', '8', 'heading', 'informative', 'Reader',
                                'Scope', 'Read Annex 1.', '', '', 'context'], strict=True))
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            for change in ({'page': '7'}, {'clause': 'A9'}, {'force': 'passed'},
                           {'behavior': ' '}, {'domain': 'unsupported'}, {'id': 'bad'}, {}):
                with self.subTest(change=change):
                    with (directory / 'ais-demo.csv').open('w', newline='') as stream:
                        writer = csv.DictWriter(stream, FIELDS)
                        writer.writeheader()
                        writer.writerow(good)
                        writer.writerow(good | {'id': 'I1-002'} | change if change else good)
                    with self.assertRaises(ValueError):
                        decisions(spans, sorted(directory.glob('*.csv')))
