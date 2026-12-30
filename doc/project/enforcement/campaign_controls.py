"""Perturb one campaign input per profile and require the specific rejection.

Use alongside a successful campaign replay of the unmodified fixtures.
The native runner needs the same build and environment for both runs.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
# Fixture, original text, replacement, expected diagnostic. A build or
# setup error is never evidence that a protocol comparison worked.
CONTROLS = (
    ('ais/M13716AisDailyManufacturerReport', 'manufacturerId = 1250999896491',
     'manufacturerId = 1250999896490', 'partB->getManufacturerId() == 1250999896491'),
    ('janus/JanusCarrierSenseBand', 'frequency=9415Hz,9465Hz',
     'frequency=9465Hz,9465Hz', 'energyBusy.front() == inside'),
    ('vdes/M20922VdesModeDimensions', '{32, 50000, 39,', '{32, 50000, 40,',
     'M.2092-2 packet-mode dimensions differ for Link ID 32'),
    ('dtn/BundleLifecycle', 'scheduleAt(SimTime(2), new cMessage("inject"))',
     'scheduleAt(SimTime(2100, SIMTIME_MS), new cMessage("inject"))', 'Incorrect initial dispatch state'),
)


def run(directory):
    directory.mkdir(parents=True, exist_ok=False)
    for name, old, new, diagnostic in CONTROLS:
        path = ROOT / 'tests/protocol' / (name + '.test')
        text = path.read_text()
        if text.count(old) != 1:
            raise ValueError(f'{path}: expected exactly one mutation site')
        with tempfile.TemporaryDirectory() as work:
            scratch = Path(work)
            for header in path.parent.glob('*.h'):
                (scratch / header.name).symlink_to(header)
            mutant = scratch / path.name
            mutant.write_text(text.replace(old, new))
            for mode in ('release', 'debug'):
                log = directory / f'{path.stem}-{mode}.log'
                with log.open('w') as stream:
                    result = subprocess.run(['tests/run-test', str(mutant)], cwd=ROOT, env=dict(os.environ, MODE=mode),
                                            stdout=stream, stderr=subprocess.STDOUT)
                if result.returncode != 1 or not any('Error:' in line and diagnostic in line
                                                      for line in log.read_text().splitlines()):
                    raise RuntimeError(f'{mode} {name}: expected rejection missing, see {log}')
                print(f'{mode} {name}: rejected as expected', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='new directory for negative control logs')
    run(parser.parse_args().directory)
