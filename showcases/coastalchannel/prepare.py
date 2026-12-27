#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Prepare the E4CO environment and an independent two-ray importer fixture."""

import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
from urllib.request import urlopen


HERE = Path(__file__).resolve().parent
SURVEY = HERE.parent / 'underwater/coruna/data'
STATIONS = {
    830: ('cc8a4a666e9de83af7eb8b8227d76dada4ae36e2cbcfb5fd225ec21108ba3426', 82841),
    208: ('44301ca1c4f2da4e4dfee5f721203827991302ca92d7348baf262873262b2402', 76678),
}
LEVELS_SHA = '46d9337936b91448760666046b9deb0b4edd47dc5f2490acdf102dfef66b8527'
FREQUENCIES = (9440, 11520, 13600)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def gauge(station):
    url = f'https://uhslc.soest.hawaii.edu/data/csv/rqds/atlantic/daily/d{station}a.csv'
    with urlopen(url, timeout=60) as response:
        raw = response.read()
    digest, may_total = STATIONS[station]
    if sha(raw) != digest:
        raise ValueError(f'Check version of {url}')
    values = {}
    for year, month, day, value in csv.reader(raw.decode().splitlines()):
        if year == '1990' and month in ('5', '6'):
            key = int(month), int(day)
            if key in values or int(value) <= 0:
                raise ValueError(f'Duplicate or missing level at {key}')
            values[key] = int(value)
    if len(values) != 61 or sum(values[5, i] for i in range(1, 32)) != may_total:
        raise ValueError('Missing record or different gauge baseline')
    return [values[6, i] for i in range(1, 31)]


def levels(fetch):
    if not fetch:
        data = (HERE / 'levels.csv').read_bytes()
    else:
        stream = io.StringIO()
        out = csv.writer(stream, lineterminator='\n')
        out.writerow(('seconds', 'coruna_mm', 'vigo_mm'))
        for i, pair in enumerate(zip(gauge(830), gauge(208))):
            out.writerow((43200 + i * 86400, *pair))
        data = stream.getvalue().encode()
    if sha(data) != LEVELS_SHA:
        raise ValueError('Wrong June gauge extract')
    return data


def prepare(output, fetch=False):
    data = levels(fetch)
    (output / 'levels.csv').write_bytes(data)
    grid = json.loads((SURVEY / 'manifest.json').read_text())
    if (grid['frameId'] != 'coruna-e4co-mbar24-east-south-up' or grid['dx'] != grid['dy'] or
            sha((SURVEY / 'depth.csv').read_bytes()) != grid['depthSha256'] or
            sha((SURVEY / 'manifest.json').read_bytes()) !=
            '27e66bfc9ebeff30ccbcfe594fcddd70be16383c6ebc2770d01404fc13fde135'):
        raise ValueError('Invalid E4CO survey or provenance')
    step = grid['dx']
    with (output / 'channel-v3.txt').open('w') as stream:
        print('E4CO-v3', grid['originX'] - step / 2, grid['originY'] - step / 2, step, file=stream)
        for i in range(121):
            phase = (0, 1, 0, -1)[i % 4]
            print(i * 21600, 1500 + 2 * phase, (1 + 0.1 * phase) * 1e-12, file=stream)
        for row in csv.DictReader(data.decode().splitlines()):
            print(row['seconds'], row['coruna_mm'], file=stream)
    prepare_arrivals(output)


def rays(distance, tx_depth, rx_depth, speed, hz):
    """Image-source solution for a flat surface, homogeneous column and clear paths."""
    f = (hz / 1000) ** 2
    loss = .11 * f / (1 + f) + 44 * f / (4100 + f) + .000275 * f + .003
    for name, image, coefficient in [('direct', rx_depth, 1), ('surface', -rx_depth, .25)]:
        length = math.sqrt(distance ** 2 + (tx_depth - image) ** 2)
        attenuation = 15 * math.log10(length) + loss * (length - 1) / 1000
        yield name, length / speed, coefficient * 10 ** (-attenuation / 10)


def prepare_arrivals(output):
    # Reuse the fixed-endpoint importer for the effective ray. The sidecar
    # retains the two delay and gain pairs that v1 deliberately collapses.
    dataset = output / 'fixed'
    dataset.mkdir()
    with (output / 'arrivals-v3.csv').open('w') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(('tx_x_m', 'tx_y_m', 'tx_depth_m', 'rx_x_m', 'rx_y_m', 'rx_depth_m',
                      'seconds', 'frequency_hz', 'path', 'delay_s', 'power_gain'))
        for time, speed in [(0, 1500), (21600, 1502), (64800, 1498)]:
            for x, depth in [(150, 10), (200, 4), (250, 2)]:
                for hz in FREQUENCIES:
                    for tap in rays(x, 10, depth, speed, hz):
                        out.writerow((0, 0, 10, x, 0, depth, time, hz, *tap))
    with (dataset / 'links.csv').open('w') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(('tx_id', 'rx_id', 'time_s', 'frequency_hz', 'power_gain', 'delay_s', 'delay_spread_s'))
        for tx, rx in [('a', 'b'), ('b', 'a')]:
            for hz in FREQUENCIES:
                direct, reflected = rays(150, 10, 10, 1500, hz)
                out.writerow((tx, rx, 0, hz, direct[2] + reflected[2], f'{direct[1]:.9f}',
                              f'{reflected[1] - direct[1]:.9f}'))
    template = HERE.parents[1] / 'tests/module/data/acoustic-generated/fixed/playback/manifest.json'
    manifest = json.loads(template.read_text())
    manifest['datasetId'] = 'e4co-image-source'
    manifest['coordinateFrame']['frameId'] = 'coruna-e4co-mbar24-east-south-up'
    manifest['endpoints'] = [{'id': 'a', 'positionM': [0, 0, -10]}, {'id': 'b', 'positionM': [150, 0, -10]}]
    manifest['linksSha256'] = sha((dataset / 'links.csv').read_bytes())
    source = (output / 'arrivals-v3.csv').read_bytes()
    (dataset / 'arrivals-v3.csv').write_bytes(source)
    manifest['sources'] = [dict(name='arrivals-v3.csv', sha256=sha(source),
                                license='LGPL-3.0-or-later')]
    (dataset / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--fetch', action='store_true', help='redownload the two original daily series')
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    prepare(args.output, args.fetch)
