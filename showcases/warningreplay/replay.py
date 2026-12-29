# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a self-contained warning replay from verified gateway and tracker records."""
import argparse
import base64
import csv
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'showcases/ais/analysis'), str(ROOT / 'tests/maritime')]
from measurements import read_run
from showcases.observatoryxiii.study import decisions, SECOND, SITES

SCENARIOS = ('CoastRestore', 'NoCoast')
POLICIES = ('existing', 'coast', 'bounded', 'adaptive')
INPUT = ROOT / 'audit/ocean/xiv'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def context(path):
    run = read_run(path)
    sources = [s for s in run.records['STATION'] if s.source and s.profile == 'classA']
    require(run.scale == -12 and len(sources) == 1 and sources[0].mmsi == 244001001, 'Unexpected AIS source')
    samples = [s for s in run.records['TRACK'] if 63 * SECOND <= s.time <= 123 * SECOND]
    require([s.time for s in samples] == [t * SECOND for t in range(63, 124)] and
            all(s.status == 1 and s.source == sources[0].station and s.age >= 0 for s in samples),
            'Missing AIS sample or invalid track')
    return [dict(second=s.time // SECOND, mmsi=sources[0].mmsi, age_ps=s.age, latitude=s.latitude,
                 longitude=s.longitude, predicted_lon=s.prediction_longitude) for s in samples]


def read(path):
    with path.open(newline='') as stream:
        return list(csv.DictReader(stream))


def collect(folder):
    tables = [read(folder / f'{name}.csv') for name in ('packets', 'summary', 'choices')]
    result = {}
    for case in SCENARIOS:
        result[case] = {}
        for policy in POLICIES:
            packets, summary, actions = [[r for r in table if (r['scenario'], r['policy']) == (case, policy)]
                                         for table in tables]
            require(len(packets) == 6 and len(summary) == 1, 'Expected one six-offer history')
            require(int(summary[0]['offered']) == len(packets), 'Offer count changed')
            ids = set()
            for row in packets:
                for key in ('source', 'site', 'scan', 'sent_ps', 'admission_ps', 'handoff_ps', 'receipt_ps'):
                    row[key] = int(row[key]) if row[key] else None
                key = row['source'], row['scan']
                require(key not in ids and key[0] in SITES and key[1] in (0, 1)
                        and SITES[key[0]] == row['site'] and row['high'] == 'True', 'Invalid reading identity')
                ids.add(key)
                row['high'] = True
                sent, admitted, handed, receipt = (row[k] for k in ('sent_ps', 'admission_ps', 'handoff_ps', 'receipt_ps'))
                require(sent == (63 + (key[0] - 42) * 3 + key[1] * 12) * SECOND and sent <= admitted
                        and (handed is None or admitted <= handed) and (receipt is None or handed is not None
                        and handed <= receipt <= 123 * SECOND), 'Invalid packet time')
                require((receipt is not None) == (row['outcome'] == 'delivered'), 'Receipt and outcome disagree')
                history = [a for a in actions if (int(a['source']), int(a['scan'])) == key]
                require(all(int(a['queue_age_ps']) == int(a['time_ps']) - admitted and
                            int(a['deadline_ps']) == sent + 40 * SECOND for a in history),
                        'Decision age or deadline disagrees with packet')
                require(all(int(a['time_ps']) <= int(b['time_ps']) for a, b in zip(history, history[1:])),
                        'Decisions out of order')
                paths = [(int(a['time_ps']), a['action']) for a in history if a['action'] != 'wait']
                require(paths == ([(handed, row['bearer'])] if handed else []), 'Path differs from decision')
                require(history and all(admitted <= int(a['time_ps']) <= sent + 40 * SECOND for a in history),
                        'Missing or out-of-window decision')
                row['choices'] = [[int(a['time_ps']), a['action'], a['reason'], int(a['remaining_mJ'])] for a in history]
            require(all((int(a['source']), int(a['scan'])) in ids for a in actions), 'Unknown decision source')
            warn = decisions(packets)
            expected = summary[0]['warning_delay_s']
            require((warn is None and not expected) or (warn is not None and
                    abs(warn - 63 - float(expected)) < 1e-8), 'Warning time changed')
            require(int(summary[0]['received']) == sum(r['receipt_ps'] is not None for r in packets), 'Receipt count changed')
            result[case][policy] = dict(packets=sorted(packets, key=lambda x: x['sent_ps']),
                                        warning=round(warn * SECOND) if warn is not None else None)
    return result


def build(folder):
    tracks = read(HERE / 'tracking.csv')
    require([int(r['second']) for r in tracks] == list(range(63, 124)), 'Incomplete tracker context')
    source = (HERE / 'player.html').read_text()
    for name in ('satellite', 'sensor', 'buoy', 'coaststation', 'auv', 'cargo'):
        payload = (ROOT / 'images/ardora/masters' / f'{name}.png').read_bytes()
        source = source.replace(f'@{name}@', 'data:image/png;base64,' + base64.b64encode(payload).decode())
    payload = json.dumps(dict(runs=collect(folder), tracks=tracks), separators=(',', ':')).replace('<', '\\u003c')
    return source.replace('@data@', payload)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ais', type=Path, help='Regenerate the context from ReliableTracking-0.csv')
    parser.add_argument('--input', type=Path, default=INPUT)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    if args.ais:
        rows = context(args.ais)
        with (HERE / 'tracking.csv').open('w', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator='\n')
            writer.writeheader()
            writer.writerows(rows)
    page = build(args.input)
    destination = HERE / 'warning.html'
    if args.check:
        require(page == destination.read_text(), 'Regenerate warning.html')
    else:
        destination.write_text(page)
