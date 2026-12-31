"""Feed independent Python waveforms to the installed native receiver."""
import csv
import os
from pathlib import Path
import struct
import subprocess

import numpy as np

from qualification import channels, render, vectors

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / 'out/janus-native'


def main():
    WORK.mkdir(exist_ok=True, parents=True)
    source = WORK / 'samples.bin'
    output = WORK / 'decisions.txt'
    _, bins = list(vectors())[2]
    cases = []
    with source.open('wb') as stream:
        for name, y, sigma in channels(render(bins)):
            for seed in range(100, 112):
                rng = np.random.default_rng(seed)
                onset = int(rng.integers(600, 5000))
                samples = np.pad(y, (onset, 800))
                samples += sigma * rng.standard_normal(len(samples))
                # INET brackets the onset. Retain the same 50-sample grid.
                skip = (onset // 50 - 6) * 50
                samples = samples[skip:]
                stream.write(struct.pack('=I', len(samples)))
                samples.tofile(stream)
                for mode in ('fixed', 'tracked', 'equalized'):
                    cases.append((name, seed, mode, onset - skip))
    subprocess.run([ROOT / 'tests/run-test', Path(__file__).with_name('NativeSamples.test').resolve()],
                   check=True, env=dict(os.environ, MODE='release', JANUS_INPUT=str(source), JANUS_OUTPUT=str(output)))
    with Path(__file__).with_name('synthetic.csv').open() as reference:
        offline = list(csv.DictReader(reference))
    with (WORK / 'results.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['channel', 'seed', 'receiver', 'onset', 'match', 'estimated_onset', 'scale', 'hits'])
        for case, line, row in zip(cases, output.read_text().splitlines(), offline, strict=True):
            fields = line.split()
            if len(fields) != 4 or fields[0] not in ('0', '1'):
                raise ValueError(line)
            writer.writerow([*case, *fields])
            if case[:3] != (row['channel'], int(row['seed']), row['receiver']):
                raise ValueError('Different trial ordering')
            if (fields[0] == '1') != (row['outcome'] == 'match'):
                raise ValueError((case, fields, row))
            if fields[0] == '1' and abs(float(fields[1]) - case[3] - float(row['start_error_samples'])) > 0.02:
                raise ValueError(('onset mismatch', case, fields, row))
    print(len(cases), 'native recovery outcomes matched, including onset checks on successful frames')


if __name__ == '__main__':
    main()
