"""Cross-check the pinned JANUS C components without linking them into ARDORA."""
import ctypes as c
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile

import numpy as np

import modem
import tracking
import waveform

HERE = Path(__file__).resolve().parent
REV = 'f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415'


def bits(data):
    return bytes(int(b) for x in data for b in f'{x:08b}')


def encode(data, prefix):
    raw = bits(b'\0' + data if prefix else data + b'\0')
    coded = c.create_string_buffer(2 * len(raw))
    out = c.create_string_buffer(len(coded))
    lib.janus_convolve(trellis, raw, len(raw), coded)
    lib.janus_interleave(coded, len(coded), out)
    return coded.raw, out.raw


def tones(frame, prefix, wrap=True):
    stream = bits(bytes.fromhex('aec7cd20')) + encode(frame[:8], prefix)[1]
    if frame[8:]:
        stream += encode(frame[8:], prefix)[1]
    return ''.join(chr(65 + 2 * lib.janus_hop_index(i % 1872 if wrap else i, 2, 13) + b)
                   for i, b in enumerate(stream))


def decode(block, data):
    n = len(block)
    coded = c.create_string_buffer(n)
    out = c.create_string_buffer(n // 2)
    lib.janus_deinterleave(bytes((ord(ch) - 65) % 2 for ch in block), n, coded)
    assert coded.raw == encode(data, True)[0]
    depth = min(45, n // 2)
    vit = c.c_void_p(lib.janus_viterbi_new(trellis, 8, depth))
    lib.janus_viterbi_execute(vit, bytes(255 * x for x in coded.raw), n, out, depth)
    lib.janus_viterbi_free(vit)
    assert out.raw[8:] == bits(data) and out.raw[:-8] != bits(data)


def frames():
    yield bytes.fromhex('4201020000000011')
    yield bytes.fromhex('4607060800002a7b')
    for header, length in [('460b0808188ff874', 2), ('460b0848f88ff821', 30),
                           ('460b0892008ff84d', 98), ('460b0913f88ff835', 478)]:
        text = b'OK' if length == 2 else bytes(32 + i * 37 % 95 for i in range(length))
        # Convert the toolkit's reflected CRC-16/IBM to MSB-first Table XXIX.
        reversed_bytes = bytes(int(f'{b:08b}'[::-1], 2) for b in text)
        crc = lib.janus_crc_16(reversed_bytes, length, 0)
        yield bytes.fromhex(header) + text + int(f'{crc:016b}'[::-1], 2).to_bytes(2, 'big')


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Run with assertions enabled')
    source = Path(sys.argv[1]).resolve()
    assert sp.check_output(['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip() == REV
    assert not sp.check_output(['git', 'status', '--porcelain'], cwd=source)
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        (root / 'janus').mkdir()
        (root / 'janus/config.h').touch()
        sp.run(['cc', '-shared', '-fPIC', '-I..', '-I' + work, '-o', root / 'codec.so',
                'convolve.c', 'trellis.c', 'hop_index.c', 'interleave.c', 'deinterleave.c',
                'viterbi.c', 'crc.c', 'utils/primes.c', '-lm'], cwd=source / 'c/src/c/janus', check=True)
        lib = c.CDLL(str(root / 'codec.so'))
        lib.janus_trellis_default.restype = lib.janus_viterbi_new.restype = c.c_void_p
        lib.janus_crc.restype = c.c_uint8
        lib.janus_crc_16.restype = c.c_uint16
        trellis = c.c_void_p(lib.janus_trellis_default())
        vectors = list(frames())
        with (root / 'input').open('w') as f:
            for frame in vectors:
                assert lib.janus_crc(frame[:7], 7, 0) == frame[7], frame.hex()
                adapted = tones(frame, True)
                continuous = tones(frame, True, wrap=False)
                first = next((i for i, pair in enumerate(zip(adapted, continuous))
                              if pair[0] != pair[1]), None)
                assert first == (1872 if len(adapted) > 1872 else None)
                print(frame.hex(), adapted, tones(frame, False, wrap=False), file=f)
        fixture = Path(sys.argv[2]) if len(sys.argv) > 2 else HERE / 'Codec.test'
        sp.run([HERE.parents[1] / 'tests/run-test', fixture], check=True,
               env=dict(os.environ, MODE='release', JANUS_INPUT=str(root / 'input'),
                        JANUS_OUTPUT=str(root / 'output')))
        for frame, actual in zip(vectors, (root / 'output').read_text().splitlines(), strict=True):
            assert actual == tones(frame, True)
            modem.verify(frame, actual)
            # Render the simulator's bins. Acquire from passband samples
            # with no supplied start time, hop bits or application data.
            slots = np.fromiter((ord(c) - 65 for c in actual), dtype=int)
            samples = np.pad(waveform.render(slots), (1247, waveform.CHIP))
            assert waveform.receive(samples, len(frame))[0] == frame
            blind = tracking.receive(samples)
            assert blind and blind.frame == frame and abs(blind.start - 1247) < 10
            # Table II lower edges and Table III presets. Compare the
            # toolkit offset formula to the modeled rectangular slots.
            for center, width in [(11520, 4160), (6000, 2080), (9700, 2600),
                                  (14080, 4160), (28000, 6500)]:
                step = width // 26
                for i, char in enumerate(actual):
                    bit = (ord(char) - 65) & 1
                    index = lib.janus_hop_index(i % 1872, 2, 13) * 2 + bit
                    assert center + (index - 13) * step == center - width // 2 + (ord(char) - 65) * step
            decode(actual[32:176], frame[:8])
            if frame[8:]:
                decode(actual[176:], frame[8:])
            print(frame[:8].hex(), len(actual), 'bins matched')
        frozen = HERE.parents[1] / 'tests/unit/JanusExternalVectors.h'
        if os.getenv('JANUS_WRITE_VECTORS') == '1':
            frozen.write_text(modem.header(vectors))
        assert frozen.read_text() == modem.header(vectors)
