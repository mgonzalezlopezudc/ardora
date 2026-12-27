# SPDX-License-Identifier: LGPL-3.0-or-later
"""Ensure the run checker detects altered calibration and power observations."""
import argparse
import tempfile
from pathlib import Path
from check_waveform_run import check


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('sca', type=Path); p.add_argument('vec', type=Path); p.add_argument('table', type=Path)
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        rows = a.table.read_text().splitlines()
        rows[4] = rows[4].split(',')[0]+',0.99'
        bad_table = d/'bad.csv'; bad_table.write_text('\n'.join(rows)+'\n')
        try: check(a.sca, a.vec, bad_table)
        except ValueError as exc:
            if 'interpolation mismatch' not in str(exc): raise
        else: raise AssertionError('altered PER curve accepted')
        lines = a.vec.read_text().splitlines()
        matches = [line.split()[1] for line in lines if line.startswith('vector ') and
                   'WaveformPerEnergy.receiver.energyConsumer powerConsumption:vector ' in line]
        if len(matches) != 1: raise ValueError('missing power vector')
        found = False
        for i, line in enumerate(lines):
            v = line.split()
            if len(v) == 4 and v[0] == matches[0] and v[3] == '0.5':
                v[3] = '0.05'; lines[i] = '\t'.join(v); found = True; break
        if not found: raise ValueError('no receiving power sample')
        bad_vec = d/'bad.vec'; bad_vec.write_text('\n'.join(lines)+'\n')
        try: check(a.sca, bad_vec, a.table)
        except ValueError as exc:
            if 'power disagrees' not in str(exc): raise
        else: raise AssertionError('altered power sample accepted')
        lines = a.vec.read_text().splitlines()
        storage, = [line.split()[1] for line in lines if line.startswith('vector ') and
                    'WaveformPerEnergy.energyStorage residualEnergyCapacity:vector ' in line]
        for i, line in enumerate(lines):
            fields = line.split()
            if len(fields) == 4 and fields[0] == storage:
                lines[i] = '\t'.join(fields[:3] + ['nan'])
                break
        bad_vec.write_text('\n'.join(lines)+'\n')
        try: check(a.sca, bad_vec, a.table)
        except ValueError as exc:
            if 'invalid observation' not in str(exc): raise
        else: raise AssertionError('nonfinite battery sample accepted')
    print('Altered PER, power and battery observations rejected')

if __name__ == '__main__': main()
