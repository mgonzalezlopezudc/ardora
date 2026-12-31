#!/usr/bin/env python3
"""Prepare a synthetic sampled optical schedule and effective acoustic replay."""

import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'examples/acousticchannels/scripts'))
from validate_mobile_channel_dataset import MobileChannelDataset


def unit(heading, pitch):
    h, p = map(math.radians, (heading, pitch))
    return (math.cos(p)*math.cos(h), math.cos(p)*math.sin(h), math.sin(p))


def optical(sample, config):
    a, b = sample['a'], sample['b']
    delta = [y-x for x, y in zip(a['position'], b['position'])]
    distance = math.sqrt(sum(x*x for x in delta))
    if not distance or sample['occluded'] or distance < config['minimumDistanceM']:
        return False
    ray = [x/distance for x in delta]
    axis = unit(a['headingDeg'] + a['headingJitterDeg'], a['pitchDeg'] + a['pitchJitterDeg'])
    normal = unit(b['headingDeg'] + b['headingJitterDeg'], b['pitchDeg'] + b['pitchJitterDeg'])
    txcos = sum(x*y for x, y in zip(axis, ray))
    rxcos = -sum(x*y for x, y in zip(normal, ray))
    if txcos < math.cos(math.radians(config['beamHalfAngleDeg'])) or rxcos < math.cos(math.radians(config['fieldOfViewHalfAngleDeg'])):
        return False
    aperture = config['apertureM2']
    if math.sqrt(aperture / math.pi) / distance > 0.01:
        return False
    solid_angle = 2*math.pi*(1-math.cos(math.radians(config['beamHalfAngleDeg'])))
    gain = min(1, aperture*max(rxcos, 0)/(solid_angle*distance**2))*math.exp(-sample['extinctionPerM']*distance)
    return gain * config['transmitPowerW'] >= config['sensitivityW']


def rays(a, b, layers, bottom, reflection, absorption):
    # Integrate each straight image path in equal segments; fold image depth at boundaries.
    result = []
    for image_z, factor in ((b[2], 1), (-b[2], reflection[0]), (-2*bottom-b[2], reflection[1])):
        displacement = (b[0]-a[0], b[1]-a[1], image_z-a[2])
        length = math.sqrt(sum(v*v for v in displacement))
        if length < 1:
            raise ValueError('ray length must be at least one metre')
        delay = 0
        # On each side of the one possible reflection, depth is monotone.
        # The same layer and vertical sign therefore form one contiguous run.
        def region(i):
            z = a[2] + displacement[2]*(i+0.5)/256
            depth = abs(z) if z > 0 else -z
            vertical_sign = -1 if z > 0 or z < -bottom else 1
            if depth > bottom:
                depth = 2*bottom-depth
            for index,layer in enumerate(layers):
                if depth <= layer['bottomDepthM']:
                    return index,vertical_sign
            raise StopIteration
        i = 0
        last = region(255)
        while i < 256:
            state = region(i)
            index,vertical_sign = state
            layer = layers[index]
            stop = 256
            if state != last:
                lo, stop = i, 255
                while lo + 1 < stop:
                    mid = (lo + stop) // 2
                    if region(mid) == state:
                        lo = mid
                    else:
                        stop = mid
            tangent = (displacement[0], displacement[1], vertical_sign*displacement[2])
            speed = layer['soundSpeedMps'] + sum(x*y for x, y in zip(layer['currentMps'], tangent))/length
            if speed <= 0:
                raise ValueError('nonpositive effective sound speed')
            term = length/256/speed
            # Preserve the original floating-point addition order.
            for _ in range(i, stop):
                delay += term
            i = stop
        gain = factor * math.exp(-absorption*length)/(length*length)
        result.append((delay, gain))
    total = sum(g for _, g in result)
    if not math.isfinite(total) or total <= 0:
        raise ValueError('total ray gain must be finite and positive')
    mean = sum(t*g for t, g in result)/total
    spread = math.sqrt(sum(g*(t-mean)**2 for t, g in result)/total)
    return min(t for t, g in result if g > 0), total, spread


def validate_environment(data):
    def check_finite(value):
        if isinstance(value, float) and not math.isfinite(value):
            raise ValueError('input contains a nonfinite number')
        if isinstance(value, dict):
            for item in value.values(): check_finite(item)
        if isinstance(value, list):
            for item in value: check_finite(item)
    check_finite(data)
    samples, cfg, ocean = data['samples'], data['optical'], data['ocean']
    if any(not isinstance(s['occluded'], bool) or any(p < 0 for p in s['noiseSourcesW']) for s in samples):
        raise ValueError('occlusion must be Boolean and noise powers nonnegative')
    bottom = ocean['bottomDepthM']
    if bottom <= 0:
        raise ValueError('bottom depth must be positive')
    for profile in [ocean] + [s.get('ocean', ocean) for s in samples]:
        layers = profile['layers']
        reflection = profile['reflectionPower']
        for layer in layers:
            current = layer['currentMps']
            if len(current) != 3 or not all(map(math.isfinite, current)):
                raise ValueError('current must have three finite components')
        if not layers or layers[-1]['bottomDepthM'] < bottom or any(a['bottomDepthM'] >= b['bottomDepthM'] for a,b in zip(layers,layers[1:])):
            raise ValueError('layers must increase and cover the bottom')
        if any(l['soundSpeedMps'] <= 0 for l in layers) or len(reflection) != 2 or not all(0 <= x <= 1 for x in reflection):
            raise ValueError('invalid sound speed or reflection')
        if profile['absorptionPerM'] < 0:
            raise ValueError('negative attenuation')
    if cfg['beamHalfAngleDeg'] <= 0 or cfg['beamHalfAngleDeg'] > 90 or cfg['fieldOfViewHalfAngleDeg'] <= 0 or cfg['fieldOfViewHalfAngleDeg'] > 90 or min(cfg['apertureM2'], cfg['minimumDistanceM'], cfg['transmitPowerW'], cfg['sensitivityW']) <= 0:
        raise ValueError('invalid optical parameters')
    if any(s['extinctionPerM'] < 0 for s in samples):
        raise ValueError('negative attenuation')
    if any(len(s[k]['position']) != 3 for s in samples for k in ('a', 'b')):
        raise ValueError('positions must have three coordinates')
    if any(not math.isfinite(sum(s['noiseSourcesW'])) for s in samples):
        raise ValueError('total noise power must be finite')
    if any(not (0 <= -s[k]['position'][2] <= bottom) for s in samples for k in ('a','b')):
        raise ValueError('endpoint outside water column')
    return samples, cfg, ocean


def prepare(source, output):
    raw = source.read_bytes()
    data = json.loads(raw)
    samples, cfg, ocean = validate_environment(data)
    bottom = ocean['bottomDepthM']
    frequencies = data['frequenciesHz']
    if len(frequencies) < 2 or any(f <= 0 for f in frequencies) or any(a >= b for a,b in zip(frequencies, frequencies[1:])):
        raise ValueError('frequencies must be positive and strictly increasing')
    if len(samples) < 2 or samples[0]['timeS'] != 0 or any(a['timeS'] >= b['timeS'] for a,b in zip(samples, samples[1:])):
        raise ValueError('samples must start at zero and have strictly increasing times')
    output.mkdir()
    def write(name, text):
        raw = text.encode('utf-8'); (output/name).write_bytes(raw)
        return hashlib.sha256(raw).hexdigest()
    write('input.json', raw.decode('utf-8'))
    endpoints = []
    for k in ('a', 'b'):
        track = ' '.join(' '.join(map(str, (s['timeS'], *s[k]['position']))) for s in samples) + '\n'
        digest = write(k+'.trace', track)
        endpoints.append(dict(id=k, relativeTrackPath=k+'.trace', sha256=digest))
    rows = ['tx_id,rx_id,time_s,frequency_hz,power_gain,delay_s,delay_spread_s']
    maxdelay = 0
    for tx, rx in (('a','b'), ('b','a')):
        for s in samples[:-1]:
            profile = s.get('ocean', ocean)
            delay, gain, spread = rays(s[tx]['position'], s[rx]['position'], profile['layers'], bottom, profile['reflectionPower'], profile['absorptionPerM'])
            maxdelay = max(maxdelay, delay)
            for f in data['frequenciesHz']:
                rows.append(f'{tx},{rx},{s["timeS"]},{f},{gain:.15g},{delay:.9f},{spread:.9f}')
    links = write('links.csv', '\n'.join(rows)+'\n')
    template = json.loads((ROOT/'examples/acousticchannels/data/synthetic-direct-path/manifest.json').read_text())
    template.update(schemaVersion=2, datasetId='synthetic-environment', sources=[dict(name='input.json', sha256=hashlib.sha256(raw).hexdigest(), license='user-supplied')], endpoints=endpoints, linksSha256=links, validTimeS=['0', str(samples[-1]['timeS'])], maxDelayS=f'{maxdelay+1:.9f}', maxPacketDurationSeconds='0.001', maxSnapshotAgeSeconds=str(max(b['timeS']-a['timeS'] for a,b in zip(samples,samples[1:]))), frequencyRangeHz=[min(data['frequenciesHz']),max(data['frequenciesHz'])], referenceFrequencyHz=data['frequenciesHz'][0])
    write('manifest.json', json.dumps(template, indent=2)+'\n')
    windows = []
    for a,b in zip(samples, samples[1:]):
        if optical(a,cfg):
            if windows and windows[-1][1] == a['timeS']:
                windows[-1][1] = b['timeS']
            else:
                windows.append([a['timeS'],b['timeS']])
    write('optical-availability.txt', ' '.join(f'{t}s' for window in windows for t in window)+'\n')
    with (output/'noise.csv').open('w', newline='') as f:
        writer = csv.writer(f); writer.writerow(['time_s','noise_power_w'])
        for s in samples[:-1]:
            writer.writerow([s['timeS'], sum(s['noiseSourcesW'])])
    MobileChannelDataset(output)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input', type=Path); p.add_argument('output', type=Path)
    args = p.parse_args()
    try:
        if args.output.exists() or args.output.is_symlink():
            raise ValueError('output already exists')
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staged = Path(directory)/'replay'
            prepare(args.input, staged)
            staged.rename(args.output)
    except (ValueError, KeyError, TypeError, OSError, StopIteration) as error:
        p.exit(2, f'prepare: {error}\n')


if __name__ == '__main__':
    main()
