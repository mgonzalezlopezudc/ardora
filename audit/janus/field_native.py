#!/usr/bin/env python3
"""Replay a bounded PCM WAV excerpt through the native blind JANUS receiver."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import wave

import numpy as np
from scipy.signal import resample_poly
from matrix import BANDS, ROOT


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def read_segment(path, start, duration, channel, target_rate):
    with wave.open(str(path), 'rb') as f:
        channels, width, rate, count = f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()
        if f.getcomptype() != 'NONE' or width not in (1, 2, 3, 4):
            raise ValueError('WAV must contain uncompressed 8, 16, 24 or 32-bit integer PCM')
        if channel < 0 or channel >= channels or rate <= 0:
            raise ValueError('Invalid channel or sample rate')
        begin, length = round(start * rate), round(duration * rate)
        if begin < 0 or length <= 0 or begin + length > count:
            raise ValueError('Requested segment is outside the WAV')
        f.setpos(begin)
        raw = f.readframes(length)
        if len(raw) != length * channels * width:
            raise ValueError('Truncated WAV segment')
    if width == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        x = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
        x = (x ^ 0x800000) - 0x800000
    else:
        x = np.frombuffer(raw, dtype={1: 'u1', 2: '<i2', 4: '<i4'}[width])
        if width == 1:
            x = x.astype(np.int16) - 128
    y = x.reshape(-1, channels)[:, channel].astype(np.float64) / (2 ** (8 * width - 1))
    divisor = math.gcd(rate, target_rate)
    if rate != target_rate:
        y = resample_poly(y, target_rate // divisor, rate // divisor)
    return y, {'sample_rate': rate, 'channels': channels, 'sample_width_bytes': width,
               'start_frame': begin, 'frame_count': length}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('wav', type=Path)
    p.add_argument('output', type=Path, help='fresh output directory under out/')
    p.add_argument('--band', choices=[b[0] for b in BANDS], required=True)
    p.add_argument('--start', type=float, required=True, help='start time in seconds')
    p.add_argument('--duration', type=float, required=True, help='duration in seconds')
    p.add_argument('--channel', type=int, required=True, help='zero-based WAV channel')
    p.add_argument('--expected', required=True, help='complete expected frame hex, including cargo')
    p.add_argument('--reference-v3', action='store_true')
    p.add_argument('--mode', choices=['release', 'debug'], default='release')
    args = p.parse_args()
    if not math.isfinite(args.start) or not math.isfinite(args.duration) or args.start < 0 or not 0 < args.duration <= 20:
        p.error('start must be nonnegative and duration must be in (0, 20] seconds')
    try:
        expected = bytes.fromhex(args.expected)
    except ValueError:
        p.error('expected must be hexadecimal bytes')
    if expected.hex() != args.expected.lower() or not 8 <= len(expected) <= 488 or expected[0] >> 4 != (3 if args.reference_v3 else 4):
        p.error('expected must be a complete v3 or v4 frame of 8 to 488 bytes without spaces')
    _, first, spacing = next(b for b in BANDS if b[0] == args.band)
    rate = spacing * 300
    wav = args.wav.resolve(strict=True)
    before = digest(wav)
    samples, metadata = read_segment(wav, args.start, args.duration, args.channel, rate)
    if not 19200 <= len(samples) <= 1000000:
        p.error('resampled excerpt must contain 19200 to 1000000 samples')
    if digest(wav) != before:
        raise ValueError('WAV changed during reading')
    out = args.output.resolve()
    if not out.is_relative_to((ROOT / 'out').resolve()):
        p.error('output must be under out/')
    out.mkdir(parents=True, exist_ok=False)
    source, result = out / 'samples.bin', out / 'result.txt'
    with source.open('wb') as f:
        f.write(struct.pack('=IIII', len(samples), first, spacing, int(args.reference_v3)))
        f.write(samples.astype('=f8').tobytes())
    env = dict(os.environ, MODE=args.mode, JANUS_FIELD_INPUT=str(source), JANUS_FIELD_OUTPUT=str(result))
    with (out / 'run.log').open('w') as log:
        subprocess.run([str(ROOT / 'tests/run-test'), str(ROOT / 'audit/janus/Field.test')], env=env,
                       stdout=log, stderr=subprocess.STDOUT, check=True, timeout=120)
    lines = result.read_text().splitlines()
    if len(lines) != 2:
        raise ValueError('Malformed native result')
    onset, scale, hits = lines[0].split()
    actual = bytes.fromhex(lines[1])
    report = {'input': str(wav), 'input_sha256': before, 'input_format': metadata,
              'band': args.band, 'channel': args.channel, 'requested_start_seconds': args.start,
              'requested_duration_seconds': args.duration, 'receiver_rate_hz': rate,
              'resampled_samples': len(samples), 'reference_v3': args.reference_v3,
              'expected_frame': expected.hex(), 'decoded_frame': actual.hex(), 'match': actual == expected,
              'onset_samples': float(onset), 'scale': float(scale), 'preamble_hits': int(hits), 'build_mode': args.mode}
    (out / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report, sort_keys=True))
    return 0 if report['match'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
