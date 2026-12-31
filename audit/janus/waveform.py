"""Band A single-frame passband interchange and clean/perturbed checks.

Wave files use mono signed 16-bit PCM at 48 kHz. No audio device is opened.
Only frame length is supplied to the receiver. Acquisition searches the
first five seconds for the 32 known chips. A common tone shift is estimated
from their phase slopes. The demodulator assumes constant chip duration.
"""
import argparse
from pathlib import Path
import wave

import numpy as np

from modem import crc, stride_for, transmit

RATE = 48000
CHIP = 300
FREQUENCIES = 9440 + 160 * np.arange(26)
PREAMBLE = transmit(bytes.fromhex('4201020000000011'))[:32]


def render(slots, taper=True, offset=0.0, multiplier=1):
    """Continuous phase, rectangular or 5 percent Tukey window per chip."""
    n = CHIP * multiplier
    phase = np.cumsum(np.repeat((FREQUENCIES[slots] + offset) * (2 * np.pi / RATE), n))
    signal = np.cos(phase).reshape(-1, n)
    if taper:
        x = np.arange(n) / (n - 1)
        ramp = np.minimum(x, 1 - x) / .025
        signal *= .5 - .5 * np.cos(np.pi * np.minimum(1, ramp))
    return signal.ravel()


def acquire(samples, n):
    # Noncoherent correlation uses only the occupied bin of each known chip.
    limit = min(5 * RATE, len(samples) - 32 * n)
    if limit < 0:
        raise ValueError('Truncated preamble')
    step = max(1, n // 16)
    windows = np.lib.stride_tricks.sliding_window_view(samples, n)
    def score(starts):
        score = np.zeros(len(starts))
        for i, index in enumerate(PREAMBLE):
            segment = windows[starts + i * n]
            oscillator = np.exp(-2j * np.pi * FREQUENCIES[index] * np.arange(n) / RATE)
            energy = np.einsum('ij,ij->i', segment, segment)
            response = np.einsum('ij,j->i', segment, oscillator)
            score += 2 * abs(response)**2 / (n * energy + 1e-20)
        winner = np.argmax(score)
        return starts[winner], score[winner] / 32
    coarse, _ = score(np.arange(0, limit + 1, step))
    start, quality = score(np.arange(max(coarse-step, 0), min(coarse+step, limit)+1))
    if quality < .25:
        raise ValueError('No qualifying preamble')
    reference = FREQUENCIES[PREAMBLE, None] * np.arange(n)
    mixed = samples[start:start+32*n].reshape(-1, n) * np.exp(-2j * np.pi * reference / RATE)
    halves = mixed.reshape(32, 2, n // 2).sum(axis=2)
    shift = np.angle(np.vdot(halves[:, 0], halves[:, 1])) * RATE / (np.pi * n)
    return int(start), float(shift)


def viterbi(soft, *, suffix=False):
    """Maximize accumulated signed tone-energy differences, with zero prefix or toolkit tail."""
    size = len(soft)
    metrics = soft[np.arange(size) * pow(stride_for(size), -1, size) % size].reshape(-1, 2)
    state = np.arange(256)
    previous = np.stack((state >> 1, (state >> 1) + 128))
    registers = (previous << 1) | (state & 1)
    signs = np.array([[1 if (x & g).bit_count() % 2 else -1 for g in (0x1af, 0x11d)]
                      for x in range(512)])[registers]
    scores = np.full(256, -np.inf)
    scores[0] = 0
    history = []
    for metric in (metrics if suffix else metrics[8:]):
        candidates = scores[previous] + (signs * metric).sum(axis=2)
        history.append(candidates.argmax(axis=0))
        scores = candidates.max(axis=0)
    current = 0 if suffix else scores.argmax()
    bits = []
    for row in reversed(history):
        bits.append(current & 1)
        current = previous[row[current], current]
    decoded = np.packbits(bits[::-1]).tobytes()
    return decoded[:-1] if suffix else decoded


def receive(samples, length, multiplier=1):
    if length != 8 and not 11 <= length <= 488:
        raise ValueError('Expected a baseline or a supported cargo frame')
    n = multiplier * CHIP
    start, shift = acquire(samples, n)
    count = 176 + (16 * (length - 7) if length > 8 else 0)
    if len(samples) - start < count * n:
        raise ValueError('Truncated data')
    signal = samples[start:start+count*n].reshape(count, n)
    # Derive the hopping pairs without knowing any payload bits.
    i = np.arange(count) % 1872
    b = 2 ** (i % 12 + 1) % 13
    pair = ((i // 156 + 1) * b + i // 12 % 13 * b**2) % 13
    oscillators = np.exp(-2j * np.pi * (FREQUENCIES[:, None] + shift) * np.arange(n) / RATE)
    energies = [abs(np.einsum('ij,ij->i', signal, oscillators[2 * pair + bit]))**2 for bit in (0, 1)]
    soft = energies[1] - energies[0]
    frame = viterbi(soft[32:176])
    if frame[0] >> 4 != 4 or crc(frame[:7], 0x107) != frame[7:]:
        raise ValueError('Baseline version or CRC failed')
    if length > 8:
        cargo = viterbi(soft[176:])
        if crc(cargo[:-2], 0x18005) != cargo[-2:]:
            raise ValueError('Cargo CRC failed')
        frame += cargo
    return frame, start, shift


def write_wav(path, samples):
    with wave.open(str(path), 'wb') as output:
        output.setparams((1, 2, RATE, 0, 'NONE', 'uncompressed'))
        output.writeframes(np.rint(samples * 24000).astype('<i2').tobytes())


def read_wav(path):
    with wave.open(str(path), 'rb') as stream:
        if stream.getparams()[:3] != (1, 2, RATE):
            raise ValueError('Expected mono signed 16-bit 48 kHz PCM')
        return np.frombuffer(stream.readframes(stream.getnframes()), dtype='<i2').astype(float) / 24000


def check():
    rng = np.random.default_rng(42)
    for hex_data in ['4201020000000011', '460b0c08208848394f9f2c472e']:
        frame = bytes.fromhex(hex_data)
        for multiplier, taper, offset in [(1, False, 0), (1, True, 27), (2, True, -13)]:
            slots = transmit(frame)
            slots[77] ^= 1
            signal = render(slots, taper, offset, multiplier)
            samples = np.pad(signal, (1739, 500))
            samples += rng.normal(0, .22, len(samples))
            recovered, start, shift = receive(samples, len(frame), multiplier)
            if recovered != frame or abs(start-1739) > 10 or abs(shift-offset) > 3:
                raise RuntimeError((recovered.hex(), start, shift))
            print(hex_data, multiplier, taper, start, round(shift, 2))
    try:
        receive(np.zeros(RATE), 8)
    except ValueError as error:
        if str(error) != 'No qualifying preamble':
            raise
    else:
        raise RuntimeError('Silence acquired')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['check', 'export', 'verify'])
    parser.add_argument('file', nargs='?', type=Path)
    parser.add_argument('frame', nargs='?', help='expected logical bytes in hex')
    parser.add_argument('--square', action='store_true')
    parser.add_argument('--multiplier', type=int, choices=[1, 2, 4], default=1)
    args = parser.parse_args()
    if args.action == 'check':
        check()
    else:
        if not args.frame or not args.file:
            parser.error('Supply a file and logical frame hex')
        expected = bytes.fromhex(args.frame)
        if args.action == 'export':
            write_wav(args.file, np.pad(render(transmit(expected), not args.square, multiplier=args.multiplier), (0, CHIP)))
        actual, start, shift = receive(read_wav(args.file), len(expected), args.multiplier)
        if actual != expected:
            raise SystemExit('Frame mismatch: ' + actual.hex())
        print(actual.hex(), 'start sample', start, 'frequency offset Hz', round(shift, 3))
