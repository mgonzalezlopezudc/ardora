"""Reproduce the Annex E comparison without running or importing ARDORA."""
from fractions import Fraction
from struct import pack
from zlib import crc32


def intervals(anchors, ratio):
    value = Fraction(0)
    for index in range(128):
        value = Fraction(anchors[index]) if index in anchors else value * Fraction(ratio)
        yield value


def nearest(value):
    # All times are positive. Round halfway cases up.
    return int(value + Fraction(1, 2))


def digest(via_nanoseconds):
    # ANEP-87 Edition A Version 2, Annex E, physical PDF page 107.
    reservation = intervals({0: "0.0033211", 60: 1, 84: 10, 103: 60, 127: 600}, "1.1")
    repeat = intervals({0: "0.033211", 21: 1, 35: 10, 46: 60, 71: 3600,
                        91: 86400, 127: 31557600}, "1.176769793407883")
    data = bytearray()
    for seconds in (*reservation, *repeat):
        if via_nanoseconds:
            ticks = (nearest(seconds * 10**9) + 5) // 10
        else:
            ticks = nearest(seconds * 10**8)
        data.extend(pack(">Q", ticks))
    assert len(data) == 256 * 8
    return crc32(data)


if __name__ == "__main__":
    assert crc32(b"123456789") == 0xCBF43926
    print("Annex E via nanoseconds", hex(digest(True)))
    print("Annex E directly to 10 ns", hex(digest(False)))
    print("JanusIntervals_1.test line 30 literal", hex(0xEA698CB7))
