"""Reconcile primary-source spans, extraction decisions and the remaining work."""
import argparse
from bisect import bisect_right
from collections import Counter, defaultdict
import csv
from hashlib import sha256
import io
import os
from pathlib import Path
import re
import sqlite3

import check_standards

ROOT = Path(__file__).resolve().parents[3]
HERE = ROOT / "doc/project/evidence/standard/inventory"

PRIMARY = {'vdes', 'ais', 'bpv7', 'tcpcl', 'janus'}
FIELDS = 'id clause page locator force role trigger behavior qualification dependencies domain'.split()
FORCE = {'mandatory', 'recommended', 'permitted', 'definition', 'informative', 'unresolved'}
DOMAIN = {'protocol', 'radio', 'equipment', 'environment', 'context'}
# These are search cues only. Negative wording may cross a line break.
CUE = re.compile(r'\b(?:shall|should|must|may|need|recommended|required|optional|prohibited|'
                 r'permitted|allowed|mandatory|forbidden|can(?:not)?|will|only)(?:\s+not)?\b', re.I)
BIB = {'bpv7': '10.1', 'tcpcl': '9.1'}
TARGETS = {'BPSEC': 'RFC9172', 'CRC16': 'ITU-T X.25', 'SABR': 'CCSDS 734.3-B-1',
           'TCPCL': 'RFC9174', 'URI': 'RFC3986', 'URIREG': 'RFC7595'}
# Raised footnote digits appear attached to the preceding identifier in the PDF text.
FOOTNOTES = {('vdes', 22, 'V.424'): 'V.42', ('vdes', 22, 'ETSI EN 301 5455'): 'ETSI EN 301 545',
             ('vdes', 93, 'RFC 54809'): 'RFC 5480'}
REFERENCE = re.compile(r'\b(?:ETSI EN 301 \d+|RFC\s?\d{3,5}|(?:ITU-[RT]\s+)?[MVPFH]\.\d{3,5}(?:\.\d+)?(?:-\d+)?|'
                       r'(?:ISO(?:/IEC)?|IEC|STANAG)\s+\d{3,6}(?::\d{4})?)\b', re.I)
# VDES has centred all-capital captions. Its mixed-case standalone "Table 7"
# under Table 24 is a cross-reference. The RFCs use title case and a colon.
CAPTIONS = {
    'vdes': re.compile(r'^[ \t]*(TABLE|FIGURE) +(\d+)[ \t]*$', re.M),
    'rfc': re.compile(r'^[ \t]*(Table|Figure) +(\d+):', re.M),
}
EXPECTED_OBJECTS = {'ais': (89, 42), 'janus': (44, 3), 'vdes': (91, 65),
                    'bpv7': (7, 2), 'tcpcl': (20, 28)}


def emit(name, columns, rows, write):
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator='\n')
    writer.writerow(columns.split())
    writer.writerows(rows)
    data = stream.getvalue().encode()
    file = HERE / name
    if write:
        file.write_bytes(data)
    elif file.read_bytes() != data:
        raise ValueError(f'{name} differs from regenerated inventory')


def source_spans(archive, key, filename, digest):
    folder = 'janus' if key == 'janus' else Path(filename).stem
    directory = check_standards.index_directory(archive, key, filename)
    doc = 'anep-87-a-v2' if key == 'janus' else folder
    text = (directory / 'documents' / doc / 'text.txt').read_text()
    db = sqlite3.connect((directory / 'index.sqlite').as_uri() + '?mode=ro', uri=True)
    try:
        spans = db.execute("""
            SELECT kind,label,start_offset,end_offset,text_sha256,source_sha256
            FROM nodes JOIN node_spans USING(node_id)
            ORDER BY start_offset,end_offset,kind,label
        """).fetchall()
    finally:
        db.close()
    # Tables and figures can overlap clause spans. Preserve each index entry,
    # and explicitly expose non-empty text outside the index for inspection.
    cursor = 0
    for kind, label, start, end, checksum, source in spans:
        if source != digest or sha256(text[start:end].encode()).hexdigest() != checksum:
            raise ValueError(f'{key} {kind} {label}: source or extracted text changed')
        if start > cursor and text[cursor:start].strip():
            yield 'unindexed', str(cursor), cursor, start, text
        yield kind, label, start, end, text
        cursor = max(cursor, end)
    if text[cursor:].strip():
        yield 'unindexed', str(cursor), cursor, len(text), text


def collect(archive, export):
    sources, headings, refs = [], {}, defaultdict(set)
    markers, bibliography, locations = {}, [], []
    pins = list(check_standards.pins())
    indexed = {Path(file).stem.upper(): key for key, file, *_ in pins if key != '—'}
    for key, filename, pages, _, digest in pins:
        if key == '—':
            continue
        category = 'primary' if key in PRIMARY else 'supporting'
        sources.append([key, category, filename, '332-337' if key == 'rr18' else f'1-{pages}', digest])
        breaks = None
        owners, objects = {}, {}
        for kind, label, start, end, text in source_spans(archive, key, filename, digest):
            if breaks is None:
                breaks = [m.start() for m in re.finditer('\f', text)]
            page0 = 332 if key == 'rr18' else 1
            first = page0 + bisect_right(breaks, start)
            last = page0 + bisect_right(breaks, end - 1)
            part = text[start:end]
            row = headings.setdefault((key, kind, label), [first, last, 0, set(), set()])
            row[1] = max(last, row[1])
            row[2] += 1
            row[3].update(start + m.start() for m in CUE.finditer(part))
            if kind == 'clause':
                owners[start] = label
                if key in {'vdes', 'bpv7', 'tcpcl'}:
                    pattern = CAPTIONS['vdes' if key == 'vdes' else 'rfc']
                    for m in pattern.finditer(part):
                        pos = start + m.start(1)
                        page = page0 + bisect_right(breaks, pos)
                        objects[m[1].lower(), m[2], pos] = (page, label)
            elif kind in {'figure', 'table'} and key in PRIMARY:
                objects.setdefault((kind, label, None), (first, start))
            if key in PRIMARY:
                for m in CUE.finditer(part):
                    pos = start + m.start()
                    hit = markers.setdefault((key, pos), [page0 + bisect_right(breaks, pos),
                                                         ' '.join(m[0].split()), []])
                    hit[2].append(f'{kind}/{label}')
                if BIB.get(key) == label and kind == 'clause':
                    for m in re.finditer(r'^ *\[([A-Z0-9-]+)\]', part, re.M):
                        name = m[1]
                        target = TARGETS.get(name, name)
                        bibliography.append([key, label, page0 + bisect_right(breaks, start + m.start()),
                                             name, target, indexed.get(target, 'unindexed')])
                for m in REFERENCE.finditer(part):
                    ref = re.sub(r'\s+', ' ', m[0].upper()).replace('ITU-R ', '').replace('ITU-T ', '')
                    ref = re.sub(r'RFC(?=\d)', 'RFC ', ref)
                    page = page0 + bisect_right(breaks, start + m.start())
                    ref = FOOTNOTES.get((key, page, ref), ref)
                    refs[key, ref.replace('RFC 0793', 'RFC 793')].add(page)
            if export:
                export.writerow([key, kind, label, first, last, start, end, part])
        for (kind, name, pos), (page, owner) in objects.items():
            # Indexed objects share their first span with the owning clause.
            if pos is None:
                owner = owners[owner]
            headings[key, 'clause', owner][4].add(f'{kind} {name}')
            locations.append([key, kind, name, page, owner])
    counts = Counter((key, kind) for key, kind, *_ in locations)
    for key, expected in EXPECTED_OBJECTS.items():
        if (counts[key, 'table'], counts[key, 'figure']) != expected:
            raise ValueError(f'{key}: check table and figure counts')
    hits = [[k, pos, page, cue, ' '.join(nodes)] for (k, pos), (page, cue, nodes) in sorted(markers.items())]
    references = [[k, r, ' '.join(map(str, sorted(p)))] for (k, r), p in sorted(refs.items())]
    return sources, headings, references, hits, bibliography, locations


def decision_files(root):
    # Preserve the original flat-file ordering in generated inventories and exports.
    return sorted(root.glob('*/*/requirements/*.csv'), key=lambda path: (path.name, str(path)))


def decisions(headings, paths):
    ids, links, by_page = {}, defaultdict(list), defaultdict(list)
    for path in paths:
        key = path.stem.split('-')[0]
        with path.open(newline='') as stream:
            rows = csv.DictReader(stream)
            if rows.fieldnames != FIELDS:
                raise ValueError(f'{path}: wrong header')
            for r in rows:
                where = f'{path.name}:{rows.line_num}'
                if None in r or any(not (r[k] or '').strip() for k in FIELDS if k not in ('qualification','dependencies')):
                    raise ValueError(f'{where}: incorrect columns or missing required field')
                if r['force'] not in FORCE or r['domain'] not in DOMAIN:
                    raise ValueError(f'{where}: unknown force or domain')
                if r['id'] in ids or not re.fullmatch(r'[A-Z][A-Z0-9]*-\d{3,}', r['id']):
                    raise ValueError(f'{where}: duplicate or invalid ID')
                node = key, 'clause', r['clause']
                if node not in headings or not headings[node][0] <= int(r['page']) <= headings[node][1]:
                    raise ValueError(f'{where}: check clause and physical page for {node}')
                ids[r['id']] = key, r['force']
                links[node].append(r['id'])
                by_page[key, r['clause'], int(r['page'])].append(r['id'])
    return links, by_page, ids


def records(path):
    with path.open(newline='') as stream:
        return list(csv.DictReader(stream))


def catalog_index(rows, decisions_by_id, statements):
    prefixes = {'ais': 'M13716', 'vdes': 'M20922', 'janus': 'ANEP87',
                'bpv7': 'RFC9171', 'tcpcl': 'RFC9174'}
    index = defaultdict(set)
    for row in rows:
        key, statement = row['decision'], row['statement']
        if key not in decisions_by_id or statement not in statements:
            raise ValueError(f'unknown catalog link: {key} {statement}')
        source, force = decisions_by_id[key]
        # Appendix 18 supplies the channel plan for the terrestrial PHY.
        compatible = (statement == 'M20922-TER-PHY' if source == 'rr18'
                      else statement.startswith(prefixes.get(source, source.upper()) + '-'))
        if not compatible or force == 'unresolved' or key in index[statement]:
            raise ValueError(f'incompatible, unresolved or duplicate link: {key} {statement}')
        index[statement].add(key)
    missing = statements - index.keys()
    if missing:
        raise ValueError(f'no inventory links for {sorted(missing)}')
    return index


def check_applicability(rows, expected):
    """Require one authored scope judgment per unlinked rule, independent of fixture counts."""
    seen = set()
    for line, row in enumerate(rows, 2):
        if (row.get('status') not in {'applicable', 'conditional', 'outside', 'review'}
                or not (row.get('basis') or '').strip() or not (row.get('decisions') or '').strip()
                or None in row):
            raise ValueError(f'applicability.csv:{line}: missing basis, decisions or invalid status')
        for key in row['decisions'].split():
            if key in seen or key not in expected or expected[key] != row.get('protocol'):
                raise ValueError(f'applicability.csv:{line}: duplicate or unexpected decision {key}')
            seen.add(key)
    missing = expected.keys() - seen
    if missing:
        raise ValueError(f'missing applicability: {sorted(missing)}')


def mapping_reports(links, decisions_by_id, write):
    project = HERE.parents[2]
    assignments = records(project / 'audit/statement-features.csv')
    index = catalog_index(records(HERE / 'catalog-links.csv'), decisions_by_id,
                          {row['statement'] for row in assignments})
    checks = defaultdict(set)
    for protocol in sorted({row['protocol'] for row in assignments}):
        path = project / 'evidence/protocol' / protocol / 'checks.md'
        for check, features, *_ in check_standards.table(path, 'Check'):
            for feature in features.split(','):
                checks[protocol, feature.strip()].add(check)
    fixtures = defaultdict(set)
    for row in records(project / 'audit/check-fixtures.csv'):
        fixtures[row['protocol'], row['check']].add(row['fixture'])
    coverage = []
    for row in assignments:
        protocol, statement, feature = row['protocol'], row['statement'], row['feature']
        related = sorted(checks[protocol, feature])
        if not related or any((protocol, check) not in fixtures for check in related):
            raise ValueError(f'check feature and fixture assignments for {feature}')
        paths = set().union(*(fixtures[protocol, check] for check in related))
        opened = [check for check in related if 'Open' in fixtures[protocol, check]]
        ids = index[statement]
        examples = sum(decisions_by_id[key][1] == 'informative' for key in ids)
        coverage.append([protocol, statement, len(ids), examples, feature,
                         ' '.join(related), len(paths - {'Open'}), ' '.join(opened)])
    emit('catalog-coverage.csv', 'protocol statement decisions informative feature related_checks '
         'distinct_fixtures open_checks', sorted(coverage), write)

    mapped = set().union(*index.values())
    gaps = []
    pending = {}
    for (source, _, clause), ids in sorted(links.items()):
        groups = defaultdict(list)
        for key in ids:
            if key not in mapped:
                force = decisions_by_id[key][1]
                groups[force if force in {'informative', 'unresolved'} else 'unmapped'].append(key)
        if groups:
            protocol = 'bpv7' if source == 'tcpcl' or source.startswith('rfc') else source
            if source in {'msc593', 'rr18'}:
                protocol = 'vdes'
            pending.update(dict.fromkeys(groups['unmapped'], protocol))
            gaps.append([source, clause, *(' '.join(groups[k]) for k in
                                          ('unmapped', 'informative', 'unresolved'))])
    check_applicability(records(HERE / 'applicability.csv'), pending)
    emit('mapping-gaps.csv', 'source clause unmapped informative unresolved', gaps, write)


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true', help='refresh the public location tables')
    parser.add_argument('--local-text', type=Path, help='new private CSV outside the repository containing licensed text')
    args = parser.parse_args()
    archive = Path(os.environ.get('ARDORA_STANDARDS_ROOT') or ROOT.parent / 'ardora-standards').resolve()
    check_standards.check_archive(archive)
    if args.local_text:
        if args.local_text.resolve().is_relative_to(ROOT):
            parser.error('Keep source extracts outside the repository')
        fd = os.open(args.local_text, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
        with os.fdopen(fd, 'w', newline='') as stream:
            writer = csv.writer(stream)
            writer.writerow('source kind label first_page last_page start end text'.split())
            sources, headings, refs, hits, bibliography, locations = collect(archive, writer)
    else:
        sources, headings, refs, hits, bibliography, locations = collect(archive, None)
    links, by_page, metadata = decisions(headings, decision_files(HERE.parent))
    mapping_reports(links, metadata, args.write)
    output = []
    for node, (first, last, spans, cues, captions) in headings.items():
        ids = links.get(node, [])
        output.append([*node, first, last, spans, len(cues), ' '.join(sorted(captions)),
                       'draft' if ids else 'pending', ' '.join(ids)])
    emit('sources.csv', 'source group filename pages sha256', sources, args.write)
    emit('sections.csv', 'source kind label first_page last_page spans cues captions status decisions', output, args.write)
    emit('references.csv', 'source mention pages', refs, args.write)
    objects = [[k, kind, label, page, clause, ' '.join(by_page[k, clause, page]), 'pending']
               for k, kind, label, page, clause in locations]
    emit('objects.csv', 'source kind label page clause nearby_decisions independent_review', objects, args.write)
    emit('cues.csv', 'source offset page cue locations', hits, args.write)
    emit('normative.csv', 'source clause page label target index', bibliography, args.write)
    print('Primary sections', Counter(k for k, kind, _ in headings if kind == 'clause' and k in PRIMARY))
    print('Draft sections', len(links), 'decision rows', sum(map(len, links.values())))


if __name__ == '__main__':
    run()
