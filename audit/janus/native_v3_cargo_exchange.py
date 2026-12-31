#!/usr/bin/env python3
"""Exchange class 016-00 cargo waveforms directly with the pinned v3 modem."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import wave

import numpy as np
import native_reference_exchange as old
import native_v3_exchange as base
import reference_exchange as ref
import waveform

ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).with_name('NativeV3CargoExchange.test')


def native(action, source, output, log):
    env = dict(os.environ, MODE='release', JANUS_V3_CARGO_ACTION=action,
               JANUS_V3_CARGO_INPUT=str(source), JANUS_V3_CARGO_OUTPUT=str(output))
    base.run([ROOT / 'tests/run-test', FIXTURE], log, env=env)


def reference_cargo(output):
    match = re.search(r'Cargo \(hex\)\s*:\s*([0-9a-fA-F ]+)', output)
    if not match:
        raise ValueError('reference did not report cargo bytes')
    return bytes.fromhex(match.group(1)).hex()


def check_reference(output, baseline, cargo):
    if (ref.packet(output).hex() != baseline or reference_cargo(output) != cargo
            or not re.search(r'CRC Validity\s*:\s*1\b', output)):
        raise ValueError('reference bytes or baseline CRC differ from expected')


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
    identities = {str(p): base.digest(p) for p in (library, tx, rx)}
    report = {'reference_revision': rev, 'sha256': identities, 'cases': {}}
    base.native = native
    for payload, baseline in [('ABCD', '321000000000035c'), ('ABCDEFGH', '3210000000000449')]:
        cargo = payload.encode().hex()
        case = out / str(len(payload))
        case.mkdir()
        ref_wav = case / 'reference.wav'
        output = base.run([tx, *common, '--stream-driver-args', ref_wav,
                           '--packet-class-id', '16', '--packet-app-type', '0',
                           '--packet-cargo', payload], case / 'reference-tx.log', timeout=30)
        check_reference(output, baseline, cargo)
        result = base.receive_native(ref_wav, case / 'native-rx')
        if result['frame'] != baseline + cargo:
            raise ValueError(f'{payload}: native returned {result}')
        raw = case / 'native.bin'
        native('transmit', baseline + cargo, raw, case / 'native-tx.log')
        samples = np.fromfile(raw, dtype='=f8')
        expected_chips = 32 + 144 + 2 * (8 * len(payload) + 8)
        if len(samples) != 300 * expected_chips + 3000 or np.max(np.abs(samples)) > 1.000001:
            raise ValueError('unexpected native waveform size or amplitude')
        native_wav = case / 'native.wav'
        with wave.open(str(native_wav), 'wb') as stream:
            stream.setparams((1, 2, 48000, 0, 'NONE', 'uncompressed'))
            stream.writeframes(np.rint(samples * 24000).astype('<i2').tobytes())
        output = base.run([rx, *common, '--stream-driver-args', native_wav],
                          case / 'reference-rx.log', timeout=30)
        check_reference(output, baseline, cargo)
        report['cases'][payload] = {'baseline': baseline, 'cargo': cargo,
                                    'reference_to_native': result,
                                    'native_to_reference': baseline + cargo,
                                    'reference_wav_sha256': base.digest(ref_wav),
                                    'native_wav_sha256': base.digest(native_wav)}
    silence = out / 'silence.wav'
    waveform.write_wav(silence, np.zeros(300 * (32 + 144 + 80) + 3000))
    bad = out / 'invalid-baseline-crc.wav'
    frame = bytes.fromhex('321000000000035c')
    old.v3_wave(frame[:-1] + bytes([frame[-1] ^ 0x80]), bad)
    report['controls'] = {}
    for name, path in [('silence', silence), ('invalid_baseline_crc', bad)]:
        result = base.receive_native(path, out / f'{name}-native')
        if result['frame'] or (name == 'invalid_baseline_crc' and result['preamble_hits'] < 28):
            raise ValueError(f'{name}: native control failed: {result}')
        output = base.run([rx, *common, '--stream-driver-args', path],
                          out / f'{name}-reference.log', timeout=30)
        if re.search(r'CRC Validity\s*:\s*1\b', output) or (name == 'silence' and re.search(r'Packet\s*: Bytes \(hex\)', output)):
            raise ValueError(f'{name}: reference reported a valid packet')
        if name == 'invalid_baseline_crc' and 'Triggering detection' not in output:
            raise ValueError('reference did not detect invalid CRC waveform')
        report['controls'][name] = {'native': result, 'reference': 'no valid packet',
                                    'wav_sha256': base.digest(path)}
    if identities != {str(p): base.digest(p) for p in (library, tx, rx)}:
        raise ValueError('binary changed during experiment')
    (out / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == '__main__':
    main()
