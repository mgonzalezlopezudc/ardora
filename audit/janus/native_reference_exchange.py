#!/usr/bin/env python3
"""Exercise native waveforms and a packet-level v3/v4 bridge with the C modem."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import wave

import numpy as np
import external_wav
import modem
import reference_exchange as ref
import tracking
import waveform

ROOT = Path(__file__).resolve().parents[2]


def version(frame, v):
    body = bytes([(frame[0] & 15) | (v << 4)]) + frame[1:7]
    return body + modem.crc(body, 0x107)


def v3_wave(frame, path):
    # Reference 3.0.5 uses a trailing zero byte for its convolutional encoder.
    bits = np.unpackbits(np.frombuffer(frame + b'\0', dtype=np.uint8))
    coded = []
    for taps in ([0, 1, 2, 3, 5, 7, 8], [0, 2, 3, 4, 8]):
        impulse = np.zeros(9, dtype=int)
        impulse[taps] = 1
        coded.append(np.convolve(bits, impulse)[:len(bits)] % 2)
    code = np.column_stack(coded).ravel()
    code = code[np.arange(len(code)) * modem.stride_for(len(code)) % len(code)]
    preamble = np.unpackbits(np.array([0xae, 0xc7, 0xcd, 0x20], dtype=np.uint8))
    symbols = np.concatenate((preamble, code))
    waveform.write_wav(path, np.pad(waveform.render(tracking._pairs(0, len(symbols)) + symbols), (1500, 1500)))


def samples(path):
    raw = external_wav.load_pcm(path)
    return np.frombuffer(raw, dtype='<i2').astype(float) / 32768


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path, help='fresh output directory under out/')
    p.add_argument('--nonzero', action='store_true', help='use reference application data 0x123440')
    args = p.parse_args()
    out = args.output.resolve()
    if not out.is_relative_to((ROOT / 'out').resolve()):
        p.error('output must be under out/')
    out.mkdir(parents=True, exist_ok=False)
    source = ref.WORK / 'reference'
    rev = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip()
    if rev != ref.REV or subprocess.check_output(['git', 'status', '--porcelain'], cwd=source, text=True).strip():
        raise ValueError('reference checkout is not clean and pinned')
    install = ref.WORK / 'install'
    common = ['--verbose', '2', '--pset-file', install / 'share/janus/etc/parameter_sets.csv', '--pset-id', '1', '--stream-driver', 'wav', '--stream-fs', '48000']
    input_wav = out / 'reference.wav'
    tx_args = ['--packet-app-data', '0x123440'] if args.nonzero else []
    tx = ref.run([install / 'bin/janus-tx', *common, '--stream-driver-args', input_wav, *tx_args], out / 'reference-tx.log')
    v3 = ref.packet(tx)
    expected_v3 = bytes.fromhex('321000001234404b') if args.nonzero else ref.EXPECTED
    if v3 != expected_v3:
        raise ValueError('unexpected reference packet')
    v4 = version(v3, 4)
    library = ROOT / 'src/libARDORA.so'
    library_hash = hashlib.sha256(library.read_bytes()).hexdigest()
    report = {'native_library_sha256': library_hash, 'reference_version_3': v3.hex(), 'native_version_4': v4.hex(), 'payload_bytes_1_to_6': v3[1:7].hex()}
    # Observe the direct incompatibility with the compiled blind receiver.
    report['direct_reference_to_native'] = external_wav.run(input_wav, v4.hex(), out / 'direct-native', 'release')
    if report['direct_reference_to_native']['match'] or report['direct_reference_to_native']['decoded_frame']:
        raise ValueError('direct reference waveform unexpectedly decoded')
    decoded = tracking.receive(samples(input_wav), suffix=True)
    if decoded is None or decoded.frame != v3:
        raise ValueError('bridge failed to decode reference waveform')
    subprocess.run([ROOT / 'tests/run-test', Path(__file__).with_name('NativeOffer.test')], check=True,
                   env=dict(os.environ, MODE='release', JANUS_OFFER=v4.hex(), JANUS_RECORDING=str(out / 'native.bin')))
    native = np.fromfile(out / 'native.bin', dtype='=f8')
    native_wav = out / 'native.wav'
    with wave.open(str(native_wav), 'wb') as w:
        w.setparams((1, 2, 48000, 0, 'NONE', 'uncompressed'))
        w.writeframes(np.rint(native * 24000).astype('<i2').tobytes())
    native_rx = ref.run([install / 'bin/janus-rx', *common, '--stream-driver-args', native_wav], out / 'direct-reference-rx.log')
    if re.search(r'Packet\s*: Bytes \(hex\)', native_rx):
        raise ValueError('direct native waveform unexpectedly decoded by reference')
    report['direct_native_to_reference'] = 'no packet'
    # The v3 -> v4 bridge regenerates a native waveform; this is not a direct decode.
    report['bridged_reference_to_native'] = external_wav.run(native_wav, v4.hex(), out / 'bridged-native', 'release')
    if not report['bridged_reference_to_native']['match']:
        raise ValueError('native receiver did not recover bridged frame')
    received = tracking.receive(samples(native_wav))
    if received is None or received.frame != v4:
        raise ValueError('bridge failed to decode native waveform')
    bridged_v3 = version(received.frame, 3)
    if bridged_v3 != v3:
        raise ValueError('payload changed during bridge')
    bridged_wav = out / 'bridged-v3.wav'
    v3_wave(bridged_v3, bridged_wav)
    output = ref.run([install / 'bin/janus-rx', *common, '--stream-driver-args', bridged_wav], out / 'bridged-reference-rx.log')
    if ref.packet(output) != v3 or not re.search(r'CRC Validity\s*:\s*1\b', output):
        raise ValueError('reference receiver did not recover bridged frame')
    report['bridged_native_to_reference'] = v3.hex()
    silent = out / 'silence.wav'
    waveform.write_wav(silent, np.zeros(len(native)))
    report['silence_native'] = external_wav.run(silent, v4.hex(), out / 'silence-native', 'release')
    if report['silence_native']['decoded_frame']:
        raise ValueError('native receiver decoded silence')
    output = ref.run([install / 'bin/janus-rx', *common, '--stream-driver-args', silent], out / 'silence-reference-rx.log')
    if re.search(r'Packet\s*: Bytes \(hex\)', output):
        raise ValueError('reference receiver decoded silence')
    report['silence_reference'] = 'no packet'
    # Encode a wrong CRC into otherwise intact waveforms. This checks CRC
    # screening, not error correction of damaged acoustic samples.
    bad4 = v4[:-1] + bytes([v4[-1] ^ 1])
    preamble = np.unpackbits(np.array([0xae, 0xc7, 0xcd, 0x20], dtype=np.uint8))
    symbols = np.concatenate((preamble, modem.code(bad4)))
    corrupt_native = out / 'invalid-crc-v4.wav'
    waveform.write_wav(corrupt_native, np.pad(waveform.render(tracking._pairs(0, len(symbols)) + symbols), (1500, 1500)))
    report['invalid_crc_native'] = external_wav.run(corrupt_native, v4.hex(), out / 'invalid-crc-native', 'release')
    if report['invalid_crc_native']['decoded_frame'] or report['invalid_crc_native']['preamble_hits'] < 28:
        raise ValueError('native invalid-CRC control was not acquired and rejected')
    bad3 = v3[:-1] + bytes([v3[-1] ^ 0x80])
    corrupt_reference = out / 'invalid-crc-v3.wav'
    v3_wave(bad3, corrupt_reference)
    try:
        result = subprocess.run([str(x) for x in [install / 'bin/janus-rx', *common, '--stream-driver-args', corrupt_reference]],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30, check=True)
    except subprocess.TimeoutExpired as exc:
        (out / 'invalid-crc-reference-rx.log').write_bytes(exc.stdout or b'')
        raise RuntimeError('reference invalid-CRC receiver timed out') from exc
    output = result.stdout
    (out / 'invalid-crc-reference-rx.log').write_text(output)
    valid = re.search(r'CRC Validity\s*:\s*1\b', output)
    if valid or 'Triggering detection' not in output:
        raise ValueError('reference invalid-CRC control was not detected and rejected')
    report['invalid_crc_reference'] = 'no valid packet'
    if hashlib.sha256(library.read_bytes()).hexdigest() != library_hash:
        raise ValueError('native library changed during experiment')
    (out / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == '__main__':
    main()
