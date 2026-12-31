#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent M.2092-2 encoder reference for the supported packet modes."""

import argparse
import sys


# Tables 1–3. The satellite VDE traces cover only the data channel.
WORDS = {
    1: "11000110111000101111000110110000",
    2: "11001010100111011000111010110000",
    3: "11001110100111011111000101001111",
    4: "11010001111011010000000101000000",
    5: "11010101111011010111111010111111",
    6: "11011001100100100000000110111111",
    7: "11011101100100100111111001000000",
    11: "11101101001011101100001001111100",
    17: "10000111001101110010010011100101",
    19: "10001111010010000010010000011010",
}

# Table 4. Factorization, primes, puncturing and termination per constituent block.
CODES = {
    4: (4, 238, (113, 31, 59, 163, 29, 181, 101, 11), 8, "8a"),
    5: (2, 144, (47, 17, 233, 127, 239, 139, 199, 163), 8, "8b"),
    6: (2, 336, (37, 101, 191, 149, 79, 131, 229, 31), 8, "8b"),
    7: (4, 264, (23, 31, 167, 223, 59, 113, 47, 211), 8, "8b"),
    11: (2, 216, (127, 191, 241, 5, 83, 109, 107, 179), 6, "6a"),
    17: (6, 312, (211, 61, 227, 239, 181, 79, 73, 193), 6, "6a"),
    19: (16, 351, (137, 101, 223, 41, 67, 131, 61, 47), 8, "8"),
    20: (2, 48, (37, 83, 211, 61, 107, 101, 149, 167), 2, "2a"),
    21: (2, 368, (139, 17, 241, 47, 109, 11, 29, 163), "7a", "7a"),
    25: (12, 398, (31, 37, 43, 47, 53, 59, 61, 67), 6, "6a"),
    28: (16, 330, (31, 37, 43, 47, 53, 59, 61, 67), 2, "2b"),
    32: (2, 156, (37, 79, 29, 139, 151, 97, 181, 157), 2, "2e"),
}
UNCODED = {1: 384, 2: 896, 3: 1408}

# Tables 5 and 6: order within a clock is X, Y0, Y1, X', Y'0, Y'1.
DATA_PATTERNS = {
    2: ("111001", "110011"),
    "7a": ("100000", "100000", "100000", "110010"),
    6: ("110000", "100010"),
    8: ("101000", "100000", "100000", "100000", "100000", "100001"),
}
TAIL_PATTERNS = {
    "2a": ("111000", "111000", "111000", "000111", "000111", "000111"),
    "2b": ("111000", "111000", "110000", "000111", "000111", "000110"),
    "2e": ("211000", "211000", "210000", "000211", "000211", "000200"),
    "7a": ("110000", "100000", "100000", "000110", "000100", "000100"),
    "8a": ("101000", "101000", "101000", "000101", "000101", "000100"),
    "8b": ("101000", "101000", "100000", "000101", "000101", "000100"),
    "6a": ("110000", "110000", "100000", "000110", "000110", "000100"),
    "8": ("101000", "101000", "101000", "000101", "000101", "000101"),
}


def step(state, bit):
    """Advance the constituent encoder in Figure 8. None selects feedback termination."""
    previous, second_previous, third_previous = state
    feedback = second_previous ^ third_previous
    systematic = feedback if bit is None else bit
    register_input = systematic ^ feedback
    parity0 = register_input ^ previous ^ third_previous
    parity1 = parity0 ^ second_previous
    return (register_input, previous, second_previous), (systematic, parity0, parity1)


def scramble(bits):
    # Figure 9 numbers stages from the input side of the shift register.
    register = [int(bit) for bit in "100101010000000"]
    for bit in bits:
        feedback = register[13] ^ register[14]
        yield bit ^ feedback
        register = [feedback, *register[:-1]]


def permutation(link):
    """Apply the one-based equations in A2-1.2.4.3 separately to each block."""
    k1, k2, primes, _, _ = CODES[link]
    for block in range(4 if link == 28 else 1):
        for s in range(1, k1 * k2 + 1):
            m = (s - 1) % 2
            i, j = divmod((s - 1) // 2, k2)
            t = (19 * i + 1) % (k1 // 2)
            q = t % 8 + 1
            c = (primes[q - 1] * j + 21 * m) % k2
            source = 2 * (t + c * (k1 // 2) + 1) - m
            yield block * k1 * k2 + source - 1


def encode(block, interleaved, puncturing, tail_pattern):
    first = second = (0, 0, 0)
    data_pattern = DATA_PATTERNS[puncturing]
    for s, bit in enumerate(block):
        first, a = step(first, bit)
        second, b = step(second, interleaved[s])
        pattern = data_pattern[s % len(data_pattern)]
        for keep, value in zip(pattern, a + b):
            if keep == "1":
                yield value

    for clock, pattern in enumerate(TAIL_PATTERNS[tail_pattern]):
        if clock < 3:
            first, a = step(first, None)
            b = (0, 0, 0)
        else:
            second, b = step(second, None)
            a = (0, 0, 0)
        for copies, value in zip(pattern, a + b):
            yield from [value] * int(copies)
    if first != (0, 0, 0) or second != (0, 0, 0):
        raise ValueError("Nonzero encoder state after termination")


def stages(link, bits):
    if link in UNCODED:
        if len(bits) != UNCODED[link]:
            raise ValueError(f"Wrong information length on Link {link}")
        permuted = []
        coded = bits + [0] * 10
    else:
        indices = list(permutation(link))
        if sorted(indices) != list(range(len(bits))):
            raise ValueError(f"Invalid permutation or information length on Link {link}")
        permuted = [bits[i] for i in indices]
        k1, k2, _, pattern, tail = CODES[link]
        size = k1 * k2
        coded = []
        for start in range(0, len(bits), size):
            stop = start + size
            coded.extend(encode(bits[start:stop], permuted[start:stop], pattern, tail))
        if link == 19:
            coded.extend([0] * 8)  # Modeling convention for the Table 8 fill.
    header = []
    if link in WORDS:
        terrestrial = "1" + "1111100110101" + "0000011001010"
        training = "010001010010010000000110011" if link == 4 else terrestrial
        header = list(map(int, "".join(bit * 2 for bit in training) + WORDS[link]))
    return permuted, coded, header + list(scramble(coded))


def compare(label, actual, expected):
    reference = "".join(map(str, expected)) or "-"
    if len(actual) != len(reference):
        raise ValueError(f"{label} length {len(actual)}, expected {len(reference)}")
    if actual != reference:
        index = next(i for i, pair in enumerate(zip(actual, reference)) if pair[0] != pair[1])
        raise ValueError(f"{label} bit {index} is {actual[index]}, expected {reference[index]}")


def etsi_crc16(data):
    # ETSI EN 301 545-2 V1.4.1 (2024-01), section 7.3.4, Figure 7-10,
    # p. 145. In position A the input passes through while feedback enters
    # stage 1 and the taps after stages 2 and 15. Position B drains the
    # register from its far end with feedback disabled and zero input.
    register = [0] * 16
    for bit in data:
        feedback = bit ^ register[-1]
        register = [feedback, *register[:-1]]
        register[2] ^= feedback
        register[15] ^= feedback
    return reversed(register)


def check_fields(link, information, coded):
    if link <= 3:
        # A3 Tables 18 and 24. End of data and CRC to end of the
        # pre-scrambler block covers exactly five terrestrial symbols.
        compare(f"Link {link} unused termination field",
                coded[{1: 384, 2: 896, 3: 1408}[link]:], [0] * 10)
    if link == 20:
        data = map(int, information[:-16])
        compare("Link 20 Figure 7-10 CRC-16", information[-16:], etsi_crc16(data))


def check_burst(link, fields):
    information, interleaved, coded, mapped = fields
    check_fields(link, information, coded)
    expected = stages(link, list(map(int, information)))
    for stage, actual, vector in zip(("interleaver", "encoder", "output"),
                                     (interleaved, coded, mapped), expected):
        compare(f"Link {link} {stage}", actual, vector)


def check_followups(stream, reference):
    for line, (link, repeated) in zip(stream, ((1, False), (1, True), (2, False),
                                             (3, False), (20, False)), strict=True):
        kind, link_text, *fields = line.split()
        if kind != "burst" or int(link_text) != link:
            raise ValueError(f"Expected a follow-up burst on Link {link}")
        if (fields[0] == reference[link]) != repeated:
            raise ValueError(f"Unexpected follow-up information word on Link {link}")
        check_burst(link, fields)


def check(stream):
    reference = {}
    pending = {("burst", link, 0) for link in UNCODED.keys() | CODES.keys()}
    pending.add(("zero", 28, 0))
    for link in CODES:
        width = (len(list(permutation(link))) - 1).bit_length()
        pending.update(("tags", link, 1 << bit) for bit in range(width))
    for line in stream:
        kind, text, *fields = line.split()
        link = int(text)
        mask = int(fields[0]) if kind == "tags" else 0
        key = kind, link, mask
        if key not in pending:
            raise ValueError(f"Unexpected or duplicate record {key}")
        pending.remove(key)
        if kind == "tags":
            _, observed = fields
            compare(f"Link {link} position mask {mask}", observed,
                    (int(bool(i & mask)) for i in permutation(link)))
        elif kind == "zero":
            before, after = fields
            compare("Zero block before scrambling", before, [0] * 84544)
            compare("Link 28 scrambler", after, scramble([0] * 84544))
        else:
            check_burst(link, fields)
            reference[link] = fields[0]
    if pending:
        raise ValueError(f"Missing records {sorted(pending)}")
    return reference


def fnv1a64(bits):
    fingerprint = 14695981039346656037
    for bit in bits:
        fingerprint = ((fingerprint ^ bit) * 1099511628211) & ((1 << 64) - 1)
    return fingerprint


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", type=argparse.FileType("r"))
    parser.add_argument("--followups", type=argparse.FileType("r"))
    args = parser.parse_args()
    if args.followups and not args.check:
        parser.error("--followups requires --check")
    if args.check:
        reference = check(args.check)
        if args.followups:
            check_followups(args.followups, reference)
        return
    for line in sys.stdin:
        if not line.strip():
            continue
        link_text, information = line.split()
        link_id = int(link_text)
        bits = [int(bit) for byte in bytes.fromhex(information) for bit in f"{byte:08b}"]
        print(f"{link_id} {fnv1a64(stages(link_id, bits)[2]):016x}")


if __name__ == "__main__":
    main()
