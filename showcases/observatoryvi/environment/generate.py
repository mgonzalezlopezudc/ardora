#!/usr/bin/env python3
"""Run three synthetic BELLHOP snapshots; pass the recorded solver path."""
import hashlib
import pathlib
import subprocess
import sys
import tempfile

solver = pathlib.Path(sys.argv[1]).resolve()
assert hashlib.sha256(solver.read_bytes()).hexdigest() == 'dddbfc44a783e4deb9de0cc0122be30c3a430caa7eabd7e9ad0f5cc819e3f001'
out = pathlib.Path(__file__).resolve().parent
rows = []
for index, (bottom, c0, cb) in enumerate([(100, 1491, 1494), (115, 1496, 1499), (130, 1501, 1504)]):
    env = f"""'Observatory VI synthetic snapshot {index}'
11520
1
'CVW'
0 0 {bottom}
0 {c0} /
{bottom} {cb} /
'A' 0
{bottom} 1500 0 1 0 0 /
1
50 /
1
1 /
1
0.10700467279516349 /
'AG'
1001
-60 60 /
1 {bottom + 1} 0.2
"""
    (out / f'snapshot{index}.env').write_text(env)
    with tempfile.TemporaryDirectory() as tmp:
        work = pathlib.Path(tmp)
        (work / 'link.env').write_text(env)
        subprocess.run([str(solver), 'link'], cwd=work, check=True, stdout=subprocess.DEVNULL)
        arr = (work / 'link.arr').read_text()
        (out / f'snapshot{index}.arr').write_text(arr)
        lines = arr.splitlines()[6:]
        rays = [list(map(float, line.split())) for line in lines if len(line.split()) == 8]
        if not rays:
            raise RuntimeError('no arrivals')
        gain = sum(ray[0] ** 2 for ray in rays)
        delay = min(ray[2] for ray in rays)
        rows.append((index, bottom, c0, cb, gain, delay))
(out / 'snapshots.csv').write_text('index,bottom_m,surface_speed_mps,bottom_speed_mps,power_gain,first_delay_s\n' + ''.join(','.join(map(str, row)) + '\n' for row in rows))
