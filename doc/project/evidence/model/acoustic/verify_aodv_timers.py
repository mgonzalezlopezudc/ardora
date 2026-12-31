"""Check the configured RFC 3561 section 10 timers in the acoustic showcase."""
import argparse
import math
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[5]
SCENARIO = ROOT / 'showcases/underwaterrouting'
# Seconds, derived independently for diameter 35 with 200 ms and 40 ms per hop.
CASES = {'AodvAcoustic': (0.2, 14, 28), 'AodvDefaultTimers': (0.04, 2.8, 5.6),
         'AodvVoid': (0.2, 14, 28)}


def check(config, lines):
    expected = dict(zip(('nodeTraversalTime', 'netTraversalTime', 'pathDiscoveryTime'), CASES[config]))
    routers = {f'UnderwaterRoutingComparison.{name}.aodv': {} for name in ('source', 'relayA', 'sink')}
    for line in lines:
        if not line.startswith('par '):
            continue
        _, module, key, value = line.split(maxsplit=3)
        if module in routers and key in (*expected, 'myRouteTimeout', 'netDiameter'):
            if key in routers[module]:
                raise ValueError(f'{config}: duplicate {module}.{key}')
            if key == 'netDiameter':
                if value != '35':
                    raise ValueError(f'{config}: unexpected diameter on {module}')
            elif not value.endswith('s'):
                raise ValueError(f'{config}: expected seconds for {module}.{key}')
            routers[module][key] = float(value.removesuffix('s'))
    for module, values in routers.items():
        if values.get('netDiameter') != 35:
            raise ValueError(f'{config}: missing diameter on {module}')
        for key, seconds in expected.items():
            # INET records products of double parameters, e.g. 5.6000000000000005s.
            if not math.isclose(values.get(key, math.nan), seconds, rel_tol=1e-14):
                raise ValueError(f'{config}: wrong {key} on {module}')
        lifetime = values.get('myRouteTimeout', math.nan)
        if not math.isfinite(lifetime) or lifetime < 2 * values['pathDiscoveryTime']:
            raise ValueError(f'{config}: invalid route lifetime on {module}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=('debug', 'release'), required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=ROOT / 'out') as directory:
        for config in CASES:
            subprocess.run([ROOT / 'bin/ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'aodv.ini',
                            '-c', config, '-r', '0', '--result-dir=' + directory], cwd=SCENARIO, check=True)
            check(config, (Path(directory) / f'{config}-#0.sca').read_text().splitlines())
            print(f'{config}: passed', flush=True)
