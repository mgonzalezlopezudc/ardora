"""Run the native blind receiver against a peer's recorded Band A PCM WAV.

This checks bytes, not the peer's identity, provenance or conformance.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import wave

ROOT = Path(__file__).resolve().parents[2]


def load_pcm(path):
    with wave.open(str(path), 'rb') as stream:
        if (stream.getnchannels(), stream.getsampwidth(), stream.getframerate(), stream.getcomptype()) != (1, 2, 48000, 'NONE'):
            raise ValueError('Expected mono uncompressed 16-bit PCM at 48 kHz')
        n = stream.getnframes()
        if not 52800 <= n <= 2880000:
            raise ValueError('Expected 1.1 to 60 seconds of samples')
        raw = stream.readframes(n)
        if len(raw) != 2 * n:
            raise ValueError('Truncated WAV data')
    return raw


def run(wav, expected_hex, output, mode):
    if len(expected_hex) % 2 or not expected_hex or expected_hex != expected_hex.lower():
        raise ValueError('Expected lowercase hex bytes')
    expected = bytes.fromhex(expected_hex)
    if expected.hex() != expected_hex or not 8 <= len(expected) <= 488 or expected[0] >> 4 != 4:
        raise ValueError('Expected version 4 frame, 8 to 488 bytes, without spaces')
    wav = wav.resolve(strict=True)
    raw = load_pcm(wav)
    output.mkdir(parents=True, exist_ok=False)
    samples = output.resolve() / 'samples.bin'
    result_file = output.resolve() / 'native-result.txt'
    with samples.open('wb') as stream:
        stream.write(struct.pack('=I', len(raw) // 2))
        # Native test consumes host-endian doubles, not PCM bytes.
        for (sample,) in struct.iter_unpack('<h', raw):
            stream.write(struct.pack('=d', sample / 32768.0))
    env = dict(os.environ, MODE=mode, JANUS_WAV_SAMPLES=str(samples), JANUS_WAV_RESULT=str(result_file))
    subprocess.run([str(ROOT / 'tests/run-test'), str(Path(__file__).with_name('ExternalWav.test'))], check=True, env=env)
    lines = result_file.read_text().splitlines()
    if len(lines) != 2:
        raise ValueError('Malformed native result')
    onset, scale, hits = lines[0].split()
    actual = bytes.fromhex(lines[1])
    report = {'wav_sha256': hashlib.sha256(wav.read_bytes()).hexdigest(),
              'expected_frame': expected.hex(), 'decoded_frame': actual.hex(),
              'match': actual == expected, 'onset_samples': float(onset),
              'scale': float(scale), 'preamble_hits': int(hits), 'build_mode': mode}
    (output / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wav', type=Path)
    parser.add_argument('expected_hex', help='independently recorded complete frame bytes')
    parser.add_argument('output', type=Path, help='new output directory')
    parser.add_argument('--mode', choices=('debug', 'release'), default='release')
    args = parser.parse_args()
    report = run(args.wav, args.expected_hex, args.output, args.mode)
    print(json.dumps(report, sort_keys=True))
    return 0 if report['match'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
