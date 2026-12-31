#!/usr/bin/env python3
"""Exercise the unmodified JANUS reference modem over passband WAVE samples."""
import argparse
import array
from pathlib import Path
import re
import subprocess
import sys
import wave

import numpy as np

import channel_check
import modem
import tracking
import waveform

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / 'out/janus-reference'
REV = 'f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415'
EXPECTED = bytes.fromhex('3210000000000055')


def run(command, log):
    result = subprocess.run([str(x) for x in command], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log.write_text(result.stdout)
    if result.returncode:
        raise RuntimeError(f'{command[0]} exited {result.returncode}; see {log}')
    return result.stdout


def packet(output):
    match = re.search(r'Packet\s*: Bytes \(hex\)\s*:\s*([^\n]+)', output)
    if not match:
        raise ValueError('reference receiver did not report packet bytes')
    return bytes(int(x, 16) for x in re.findall(r'\b[0-9a-fA-F]{2}\b', match[1]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, help='also receive this mono S16 WAVE')
    parser.add_argument('--expected', help='expected hexadecimal bytes for --input')
    args = parser.parse_args()
    if bool(args.input) != bool(args.expected):
        parser.error('--input and --expected must be supplied together')
    source = WORK / 'reference'
    actual = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip()
    if actual != REV or subprocess.check_output(['git', 'status', '--porcelain'], cwd=source, text=True).strip():
        raise RuntimeError('reference source must be clean and at the pinned revision')
    install = WORK / 'install'
    common = ['--verbose', '2', '--pset-file', install / 'share/janus/etc/parameter_sets.csv',
              '--pset-id', '1', '--stream-driver', 'wav', '--stream-fs', '48000']
    wav = WORK / 'reference.wav'
    tx = run([install / 'bin/janus-tx', *common, '--stream-driver-args', wav], WORK / 'tx.log')
    if packet(tx) != EXPECTED:
        raise ValueError('reference transmitter packet changed')
    with wave.open(str(wav), 'rb') as source_wav:
        if (source_wav.getnchannels(), source_wav.getsampwidth(), source_wav.getframerate()) != (1, 2, 48000):
            raise ValueError('expected mono S16 48 kHz reference WAVE')
        samples = array.array('h', source_wav.readframes(source_wav.getnframes()))
    if sys.byteorder != 'little':
        samples.byteswap()
    floats = array.array('f', (sample / 32768 for sample in samples))
    if sys.byteorder != 'little':
        floats.byteswap()
    with (WORK / 'reference.f32').open('wb') as output:
        floats.tofile(output)
    # Independent Python adapter: v3 ends the convolutional input with eight
    # zeros; the native v4 vectors use a zero prefix. It is not ARDORA TX.
    bits = np.unpackbits(np.frombuffer(EXPECTED + b'\0', dtype=np.uint8))
    parity = []
    for taps in ([0, 1, 2, 3, 5, 7, 8], [0, 2, 3, 4, 8]):
        pulse = np.zeros(9, dtype=int)
        pulse[taps] = 1
        parity.append(np.convolve(bits, pulse)[:len(bits)] % 2)
    coded = np.column_stack(parity).ravel()
    coded = coded[np.arange(len(coded)) * modem.stride_for(len(coded)) % len(coded)]
    preamble = np.unpackbits(np.array([0xae, 0xc7, 0xcd, 0x20], dtype=np.uint8))
    symbols = np.concatenate((preamble, coded))
    bins = tracking._pairs(0, len(symbols)) + symbols
    adapter = WORK / 'adapter-v3.wav'
    waveform.write_wav(adapter, np.pad(waveform.render(bins), (1500, 1500)))

    # The monitor acquires the reference samples without a supplied onset.
    samples = np.asarray(floats, dtype=float)
    reception = tracking.receive(samples, suffix=True)
    if reception is None or reception.frame != EXPECTED:
        raise ValueError('blind monitor did not decode reference samples in v3 suffix mode')
    if tracking.receive(samples) is not None:
        raise ValueError('reference samples unexpectedly decoded in native v4 prefix mode')
    print(f'blind monitor: {reception.frame.hex()}, onset {reception.start}, v3 suffix mode')

    native_frame, native_bins = next(channel_check.vectors())
    if native_frame.hex() != '4201020000000011':
        raise ValueError('unexpected first frozen native vector')
    native = WORK / 'ardora-v4.wav'
    waveform.write_wav(native, np.pad(waveform.render(native_bins), (1500, 1500)))
    native_rx = run([install / 'bin/janus-rx', *common, '--stream-driver-args', native],
                    WORK / 'native-v4-rx.log')
    if 'Triggering detection' not in native_rx or re.search(r'Packet\s*: Bytes \(hex\)', native_rx):
        raise ValueError('native v4 negative-control outcome changed; see native-v4-rx.log')
    print(f'{native}: reference detected signal but reported no packet')

    for path, expected, log in [(wav, EXPECTED, WORK / 'self-rx.log'),
                                (adapter, EXPECTED, WORK / 'adapter-rx.log')] + (
            [(args.input.resolve(), bytes.fromhex(args.expected), WORK / 'external-rx.log')]
            if args.input else []):
        rx = run([install / 'bin/janus-rx', *common, '--stream-driver-args', path], log)
        received = packet(rx)
        if received != expected or not re.search(r'CRC Validity\s*:\s*1\b', rx):
            raise ValueError(f'{path}: received {received.hex()} or invalid CRC; see {log}')
        print(f'{path}: decoded {received.hex()}, CRC valid')
    print(f'{WORK / "reference.f32"}: {len(floats)} float32 samples at 48000 Hz')


if __name__ == '__main__':
    main()
