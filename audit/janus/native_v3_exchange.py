#!/usr/bin/env python3
"""Exchange native v3 baseline waveforms directly with the pinned C modem."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import wave

import numpy as np
import external_wav
import native_reference_exchange as old
import reference_exchange as ref
import waveform

ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).with_name('NativeV3Exchange.test')


def run(command, log, *, env=None, timeout=120):
    try:
        result = subprocess.run([str(x) for x in command], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, env=env, timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        log.write_bytes(exc.stdout or b'')
        raise RuntimeError(f'{command[0]} timed out after {timeout} seconds; see {log}') from exc
    log.write_bytes(result.stdout)
    if result.returncode:
        raise RuntimeError(f'{command[0]} exited {result.returncode}; see {log}')
    return result.stdout.decode(errors='replace')


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def native(action, source, output, log):
    env = dict(os.environ, MODE='release', JANUS_V3_ACTION=action,
               JANUS_V3_INPUT=str(source), JANUS_V3_OUTPUT=str(output))
    run([ROOT / 'tests/run-test', FIXTURE], log, env=env)


def receive_native(wav, directory):
    directory.mkdir()
    raw = external_wav.load_pcm(wav)
    values = np.frombuffer(raw, dtype='<i2').astype('=f8') / 32768
    samples = directory / 'samples.bin'
    with samples.open('wb') as stream:
        stream.write(struct.pack('=I', len(values)))
        stream.write(values.tobytes())
    result = directory / 'result.txt'
    native('receive', samples, result, directory / 'run.log')
    lines = result.read_text().splitlines()
    if len(lines) != 2:
        raise ValueError('malformed native result')
    onset, scale, hits = lines[0].split()
    return {'frame': bytes.fromhex(lines[1]).hex(), 'onset_samples': float(onset),
            'scale': float(scale), 'preamble_hits': int(hits)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='fresh directory under out/')
    args = parser.parse_args()
    out = args.output.resolve()
    if not out.is_relative_to((ROOT / 'out').resolve()):
        parser.error('output must be under out/')
    out.mkdir(parents=True, exist_ok=False)
    source = ref.WORK / 'reference'
    rev = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip()
    if rev != ref.REV or subprocess.check_output(['git', 'status', '--porcelain'], cwd=source, text=True).strip():
        raise ValueError('reference checkout is not clean and pinned')
    install = ref.WORK / 'install'
    tx, rx = install / 'bin/janus-tx', install / 'bin/janus-rx'
    common = ['--verbose', '2', '--pset-file', install / 'share/janus/etc/parameter_sets.csv',
              '--pset-id', '1', '--stream-driver', 'wav', '--stream-fs', '48000']
    library = ROOT / 'src/libARDORA.so'
    identities = {str(p): digest(p) for p in (library, tx, rx)}
    report = {'reference_revision': rev, 'sha256': identities, 'cases': {}}
    for name, extra, expected in [('zero', [], '3210000000000055'),
                                  ('nonzero', ['--packet-app-data', '0x123440'], '321000001234404b')]:
        case = out / name
        case.mkdir()
        ref_wav = case / 'reference.wav'
        output = run([tx, *common, '--stream-driver-args', ref_wav, *extra], case / 'reference-tx.log', timeout=30)
        if ref.packet(output).hex() != expected:
            raise ValueError(f'{name}: reference transmitted unexpected bytes')
        native_result = receive_native(ref_wav, case / 'native-rx')
        if native_result['frame'] != expected:
            raise ValueError(f'{name}: native received {native_result}')
        raw = case / 'native.bin'
        native('transmit', expected, raw, case / 'native-tx.log')
        native_wav = case / 'native.wav'
        native_samples = np.fromfile(raw, dtype='=f8')
        if len(native_samples) != 55800 or np.max(np.abs(native_samples)) > 1.000001:
            raise ValueError('unexpected native waveform size or amplitude')
        with wave.open(str(native_wav), 'wb') as stream:
            stream.setparams((1, 2, 48000, 0, 'NONE', 'uncompressed'))
            stream.writeframes(np.rint(native_samples * 24000).astype('<i2').tobytes())
        output = run([rx, *common, '--stream-driver-args', native_wav], case / 'reference-rx.log', timeout=30)
        if ref.packet(output).hex() != expected or not re.search(r'CRC Validity\s*:\s*1\b', output):
            raise ValueError(f'{name}: reference failed exact bytes or CRC check')
        report['cases'][name] = {'expected_frame': expected, 'reference_to_native': native_result,
                                 'native_to_reference': expected,
                                 'reference_wav_sha256': digest(ref_wav), 'native_wav_sha256': digest(native_wav)}
    # Silence and an invalid CRC are checked against both receivers. The CRC
    # corruption precedes FEC; it tests screening rather than error correction.
    silence = out / 'silence.wav'
    waveform.write_wav(silence, np.zeros(55800))
    bad = out / 'invalid-crc.wav'
    frame = bytes.fromhex('321000001234404b')
    old.v3_wave(frame[:-1] + bytes([frame[-1] ^ 0x80]), bad)
    report['controls'] = {}
    for name, path in [('silence', silence), ('invalid_crc', bad)]:
        result = receive_native(path, out / f'{name}-native')
        if result['frame'] or (name == 'invalid_crc' and result['preamble_hits'] < 28):
            raise ValueError(f'{name}: native control failed: {result}')
        output = run([rx, *common, '--stream-driver-args', path], out / f'{name}-reference.log', timeout=30)
        if re.search(r'CRC Validity\s*:\s*1\b', output) or (name == 'silence' and re.search(r'Packet\s*: Bytes \(hex\)', output)):
            raise ValueError(f'{name}: reference control produced a valid packet')
        if name == 'invalid_crc' and 'Triggering detection' not in output:
            raise ValueError('reference invalid CRC waveform was not detected')
        report['controls'][name] = {'native': result, 'reference': 'no valid packet', 'wav_sha256': digest(path)}
    if identities != {str(p): digest(p) for p in (library, tx, rx)}:
        raise ValueError('binary changed during experiment')
    (out / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == '__main__':
    main()
