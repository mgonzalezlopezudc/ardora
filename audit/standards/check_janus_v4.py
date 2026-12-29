"""Compare the 256 packet version 4 durations with ANEP-87 A v2, Annexes B and C."""
import hashlib
from pathlib import Path
import subprocess
import sys
from decimal import Decimal

SOURCE = "dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549"


def durations(pdf, first, last):
    text = subprocess.check_output(
        ["pdftotext", "-layout", "-f", str(first), "-l", str(last), str(pdf), "-"],
        text=True,
    )
    entries = {}
    for line in text.splitlines():
        # Both annexes print up to two five-column groups per line.
        fields = line.replace(",", ".").split()
        if len(fields) not in (5, 10) or not fields[0].isdigit():
            continue
        for offset in range(0, len(fields), 5):
            token = fields[offset]
            if token == "1274" and first == 35:
                token = "127"  # Raised footnote 4 on PDF page 37.
            index = int(token)
            if index in entries:
                raise ValueError(f"duplicate index {index}")
            entries[index] = Decimal(fields[offset + 1])
    if set(entries) != set(range(128)):
        raise ValueError(f"unexpected indices on pages {first}–{last}: {set(entries) ^ set(range(128))}")
    return entries


def baseline(version):
    # Table I in wire order. Tx/Rx is set, class 1, type 0, schedule clear.
    value = (version << 52) | (1 << 49) | (1 << 40) | (1 << 33)
    data = value.to_bytes(7, "big")
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ (0x07 if crc & 0x80 else 0)) & 0xff
    return (data + bytes([crc])).hex()


def main(pdf):
    if hashlib.sha256(pdf.read_bytes()).hexdigest() != SOURCE:
        raise ValueError("expected the reviewed ANEP-87 Edition A Version 2 PDF")
    for version, expected in [(3, "3201020000000026"), (4, "4201020000000011")]:
        if baseline(version) != expected:
            raise ValueError(f"baseline mismatch for packet version {version}")
    reservation = durations(pdf, 35, 37)
    repeat = durations(pdf, 39, 40)
    for i in range(128):
        e, m = divmod(i, 16)
        seconds = Decimal(((m + 16) * 2**e - 14) * 4) / 25
        if seconds != reservation[i]:
            raise ValueError(f"Annex B index {i}: formula {seconds}, table {reservation[i]}")
        e, m = divmod(i, 32)
        seconds = (m + 1) * 60**e * 3
        if seconds != repeat[i]:
            raise ValueError(f"Annex C index {i}: formula {seconds}, table {repeat[i]}")
    print(f"256 durations agree. Reservation 84 = {reservation[84]} s. Repeat 35 = {repeat[35]} s.")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
