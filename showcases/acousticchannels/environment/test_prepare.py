import copy
import csv
import json
import math
import random
from pathlib import Path
import tempfile
import unittest

import prepare
from link_study import evaluate


class PreparationTest(unittest.TestCase):
    def test_invalid_environment_rejected_by_both_consumers(self):
        for field, value, reason in [('currentMps', [], 'three finite'),
                                     ('absorptionPerM', -1, 'negative attenuation'),
                                     ('absorptionPerM', 100, 'total ray gain'),
                                     ('noiseSourcesW', [1e308, 1e308], 'total noise'),
                                     ('apertureM2', 0, 'optical parameters')]:
            data = json.loads(Path(__file__).with_name('example.json').read_text())
            target = next(item for item in (data['ocean'], data['ocean']['layers'][0],
                                            data['samples'][0], data['optical']) if field in item)
            target[field] = value
            with self.subTest(field=field, value=value), tempfile.TemporaryDirectory() as directory:
                source = Path(directory)/'input.json'
                source.write_text(json.dumps(data))
                with self.assertRaisesRegex(ValueError, reason):
                    prepare.prepare(source, Path(directory)/'replay')
                with self.assertRaisesRegex(ValueError, reason):
                    evaluate(data, 10, 1500, 1, 1, 5)

    def test_example_and_boundaries(self):
        source = Path(__file__).with_name('example.json')
        data = json.loads(source.read_text())
        self.assertTrue(prepare.optical(data['samples'][0], data['optical']))
        self.assertFalse(prepare.optical(data['samples'][1], data['optical']))
        data['samples'][0]['a']['headingJitterDeg'] = 30
        self.assertFalse(prepare.optical(data['samples'][0], data['optical']))
        data['samples'][0]['a']['headingJitterDeg'] = 0
        data['samples'][0]['extinctionPerM'] = 10
        self.assertFalse(prepare.optical(data['samples'][0], data['optical']))
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)/'replay'
            prepare.prepare(source, output)
            self.assertEqual((output/'optical-availability.txt').read_text(), '0s 5s\n')
            self.assertIn('0,3e-12', (output/'noise.csv').read_text())
            self.assertEqual(len((output/'links.csv').read_text().splitlines()), 9)

    def test_direct_and_reflected_paths(self):
        layer = {'bottomDepthM': 100, 'soundSpeedMps': 1500, 'currentMps': [0, 0, 0]}
        delay, gain, spread = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [0, 0], 0)
        self.assertAlmostEqual(delay, 20/1500)
        self.assertAlmostEqual(gain, 1/400)
        self.assertAlmostEqual(spread, 0)
        _, reflected_gain, reflected_spread = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [1, 0], 0)
        self.assertAlmostEqual(reflected_gain, 1/400 + 1/800)
        self.assertGreater(reflected_spread, 0)
        layer['currentMps'] = [10, 0, 0]
        forward = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [0, 0], 0)[0]
        reverse = prepare.rays([20, 0, -10], [0, 0, -10], [layer], 100, [0, 0], 0)[0]
        self.assertAlmostEqual(forward, 20/1510)
        self.assertAlmostEqual(reverse, 20/1490)

    def test_ray_midpoints_match_scalar_integration(self):
        def scalar(a, b, layers, bottom):
            paths = []
            for image, factor in ((b[2], 1), (-b[2], .5), (-2*bottom-b[2], .2)):
                delta = (b[0]-a[0], b[1]-a[1], image-a[2])
                length = math.sqrt(sum(x*x for x in delta))
                delay = 0
                for i in range(256):
                    z = a[2] + delta[2]*(i+.5)/256
                    depth = abs(z) if z > 0 else -z
                    sign = -1 if z > 0 or z < -bottom else 1
                    if depth > bottom:
                        depth = 2*bottom-depth
                    layer = next(layer for layer in layers if depth <= layer['bottomDepthM'])
                    tangent = (delta[0], delta[1], sign*delta[2])
                    speed = layer['soundSpeedMps'] + sum(x*y for x, y in zip(layer['currentMps'], tangent))/length
                    if speed <= 0:
                        raise ValueError('nonpositive effective sound speed')
                    delay += length/256/speed
                paths.append((delay, factor*math.exp(-.001*length)/(length*length)))
            total = sum(g for _, g in paths)
            mean = sum(t*g for t, g in paths)/total
            spread = math.sqrt(sum(g*(t-mean)**2 for t, g in paths)/total)
            return min(t for t, g in paths if g > 0), total, spread

        rng = random.Random(107)
        for i in range(200):
            # Include thin layers and exact surface, bottom and layer edges.
            edges = sorted(rng.sample(range(1, 100), i % 8)) + [100]
            layers = [dict(bottomDepthM=edge, soundSpeedMps=rng.randint(1400, 1550),
                           currentMps=[rng.uniform(-1, 1) for _ in range(3)]) for edge in edges]
            a = [0, 0, -rng.choice([0, 100, *edges, rng.uniform(0, 100)])]
            b = [50, -3, -rng.choice([0, 100, *edges, rng.uniform(0, 100)])]
            with self.subTest(i=i):
                self.assertEqual(prepare.rays(a, b, layers, 100, [.5, .2], .001),
                                 scalar(a, b, layers, 100))
        midpoint = 100 * 127.5 / 256
        for edge in (math.nextafter(midpoint, 0), midpoint, math.nextafter(midpoint, 100)):
            layers = [dict(bottomDepthM=edge, soundSpeedMps=1450, currentMps=[1, 0, 1]),
                      dict(bottomDepthM=100, soundSpeedMps=1550, currentMps=[-1, 0, -1])]
            self.assertEqual(prepare.rays([0, 0, 0], [50, 0, -100], layers, 100, [.5, .2], .001),
                             scalar([0, 0, 0], [50, 0, -100], layers, 100))
        layers = [dict(bottomDepthM=100, soundSpeedMps=1500, currentMps=[-1500, 0, 0])]
        with self.assertRaisesRegex(ValueError, 'nonpositive effective'):
            prepare.rays([0, 0, -10], [50, 0, -10], layers, 100, [.5, .2], .001)

    def test_changing_ocean_profile_reaches_replay(self):
        data = json.loads(Path(__file__).with_name('example.json').read_text())
        data['samples'][1]['ocean'] = copy.deepcopy(data['ocean'])
        data['samples'][1]['ocean']['layers'][0]['soundSpeedMps'] = 1000
        data['samples'][1]['ocean']['reflectionPower'] = [0, 0]
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/'input.json'
            source.write_text(json.dumps(data))
            output = Path(directory)/'replay'
            prepare.prepare(source, output)
            with (output/'links.csv').open() as stream:
                rows = list(csv.DictReader(stream))
            later = next(r for r in rows if r['tx_id'] == 'a' and r['time_s'] == '5')
            self.assertAlmostEqual(float(later['delay_s']), 0.02)
            self.assertAlmostEqual(float(later['delay_spread_s']), 0)


if __name__ == '__main__':
    unittest.main()
