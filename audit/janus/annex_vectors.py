"""Recompute the fixed Annex D test inputs without using the ARDORA codec."""
from pathlib import Path
import re


def remainder(value, polynomial):
    """Polynomial long division with zero initial state and no reflection."""
    value <<= polynomial.bit_length() - 1
    while value.bit_length() >= polynomial.bit_length():
        value ^= polynomial << (value.bit_length() - polynomial.bit_length())
    return value


def bits(*fields):
    return ''.join(format(value % (1 << width), f'0{width}b') for width, value in fields)


def frame(user, kind, application, cargo=''):
    if cargo:
        cargo += '0' * (-len(cargo) % 8)
        cargo += format(remainder(int(cargo, 2), 0x18005), '016b')
        # Annex B in milliseconds. One octet costs 100 ms in Band A.
        required = 100 * (1 + len(cargo) // 8)
        index = next(i for i in range(128) if 160 * ((16 + i % 16) * 2**(i // 16) - 14) >= required)
        application = format(index, '08b') + application
    if len(application) != 34:
        raise ValueError((user, kind, len(application)))
    flags = 0x46 if cargo or user == 13 else 0x42
    header = flags << 48 | user << 40 | kind << 34 | int(application, 2)
    result = f'{header:014x}{remainder(header, 0x107):02x}'
    if cargo:
        result += format(int(cargo, 2), f'0{len(cargo) // 4}x')
    return result


def vectors():
    yield frame(0, 8, bits((4, 9), (6, 3), (7, 32), (7, 5), (2, 2), (8, 73)))
    yield frame(12, 51, bits((4, 1), (8, 49), (4, 9), (4, 5), (3, 2), (2, 3), (1, 1), (8, 0)))
    yield frame(17, 0, bits((27, 1234567), (5, 30), (2, 3)))
    yield frame(13, 0, bits((8, 31), (1, 1), (6, 13), (6, 21), (8, 113), (3, 5), (1, 1), (1, 0)))
    yield frame(0, 1, bits((1, 0), (8, 17), (8, 255), (9, 14)),
                bits((10, 1023), (24, -321), (25, 547), (13, 42), (9, 7), (9, 9)))
    yield frame(2, 8, bits((9, 44), (4, 9), (10, 1022), (3, 1)),
                bits((30, 211234567), (24, -37), (25, 500), (8, 84), (9, 20), (4, 5),
                     (4, 11), (10, 731), (30, 214567890), (16, -3), (16, 17), (8, 1), (9, 3), (4, 4)))
    for kind, control in [(2, ''), (3, '01001111'), (4, '0100111000000001')]:
        cargo = control + bits((7, ord('O')), (7, ord('K')))
        yield frame(11, kind, bits((7, (len(cargo) + 7) // 8 + 1), (8, 17), (8, 9), (3, 4 if kind == 2 else 0)), cargo)
    yield frame(11, 3, bits((7, 2), (8, 9), (8, 17), (3, 0)), '10001110')
    yield frame(8, 50, bits((10, 511), (4, 13), (8, 155), (10, 512), (2, 2)))


if __name__ == '__main__':
    fixture = Path(__file__).resolve().parents[2] / 'tests/unit/JanusAnnexD_1.test'
    fixed = re.findall(r'"([0-9a-f]{16,})"', fixture.read_text())
    if sorted(fixed) != sorted(vectors()):
        raise SystemExit('Mismatch between Annex D field calculation and fixture')
    print(f'{len(fixed)} fixed Annex D frames matched')
