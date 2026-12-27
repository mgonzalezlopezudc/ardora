#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Apply the existing native waypoint checker to retained run vectors."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'showcases/underwaterranging'))
from check_fusion import read_vectors
from check_waypoint_navigation import verify

folder = Path(sys.argv[1])
for i, config in enumerate(('Guarded', 'GuardedNoRanges')):
    files = list((folder / str(i)).glob('*.vec'))
    if len(files) != 1:
        raise ValueError(f'{config}: expected one vector file')
    result, _ = verify(config, read_vectors(files[0]))
    if config == 'Guarded':
        assert result['accepted'] == 4 and result['outsideTolerance'] == 0
        assert result['missionTime'] == 27.0
    else:
        assert result['accepted'] == 0 and result['missionTime'] is None
    print(config, json.dumps(result, sort_keys=True))
