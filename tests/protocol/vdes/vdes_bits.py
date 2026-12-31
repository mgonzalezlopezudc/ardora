#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent M.2092-2 encoder reference for the supported packet modes."""

import argparse
from itertools import permutations
import sys


# Table 3 in ascending ID order, transcribed independently of Table 2.
HEADER_WORDS = (
    0xc2e28e4f, 0xc6e2f1b0, 0xca9d8eb0, 0xce9df14f, 0xd1ed0140, 0xd5ed7ebf, 0xd99201bf, 0xdd927e40,
    0xe151bd7c, 0xe551c283, 0xe92ebd83, 0xed2ec27c, 0xf25e3273, 0xf65e4d8c, 0xfa21328c, 0xfe214d73,
    0x83375b1a, 0x873724e5, 0x8b485be5, 0x8f48241a, 0x9038d415, 0x9438abea, 0x9847d4ea, 0x9c47ab15,
    0xa0846829, 0xa48417d6, 0xa8fb68d6, 0xacfb1729, 0xb38be726, 0xb78b98d9, 0xbbf4e7d9, 0xbff49826,
    0x400b67d9, 0x440b1826, 0x48746726, 0x4c7418d9, 0x5304e8d6, 0x57049729, 0x5b7be829, 0x5f7b97d6,
    0x63b854ea, 0x67b82b15, 0x6bc75415, 0x6fc72bea, 0x70b7dbe5, 0x74b7a41a, 0x78c8db1a, 0x7cc8a4e5,
    0x01deb28c, 0x05decd73, 0x09a1b273, 0x0da1cd8c, 0x12d13d83, 0x16d1427c, 0x1aae3d7c, 0x1eae4283,
    0x226d81bf, 0x266dfe40, 0x2a128140, 0x2e12febf, 0x31620eb0, 0x3562714f, 0x391d0e4f, 0x3d1d71b0,
)
# Satellite VDE traces cover only the data channel.
HEADER_LINKS = (1, 2, 3, 4, 5, 6, 7, 11, 17, 19)

# M.2092-2 A2-1.2.3.4, Table 2: rows multiply the six ID bits
# in most-significant-first order over GF(2).
HEADER_ROWS = tuple(row.replace(" ", "") for row in (
    "10 00 00 10 11 10 10 01 11 10 10 01 10 01 01 10",
    "01 00 00 01 11 01 01 01 11 01 01 01 01 01 01 01",
    "00 10 00 11 10 11 00 11 00 11 00 11 00 11 00 11",
    "00 01 00 11 00 00 11 11 10 00 11 11 00 00 11 11",
    "00 00 10 00 01 11 11 11 00 00 00 00 11 11 11 11",
    "00 00 01 00 00 00 00 00 01 11 11 11 11 11 11 11",
))
HEADER_MASK = "11000010111000101000111001001111"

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
# Direct boundary probes only; these are not normal burst/check IDs.
BOUNDARY_CODES = {
    33: (8, 535, (59, 37, 157, 167, 239, 83, 163, 29), 4, "4a"),
    34: (16, 260, (163, 157, 149, 137, 197, 47, 241, 251), 4, None),
}
UNCODED = {1: 384, 2: 896, 3: 1408}

# Tables 5 and 6: order within a clock is X, Y0, Y1, X', Y'0, Y'1.
DATA_PATTERNS = {
    2: ("111001", "110011"),
    4: ("110010",),
    "7a": ("100000", "100000", "100000", "110010"),
    6: ("110000", "100010"),
    8: ("101000", "100000", "100000", "100000", "100000", "100001"),
}
TAIL_PATTERNS = {
    "0": ("311000", "311000", "311000", "000311", "000311", "000311"),
    "1": ("311000", "311000", "211000", "000211", "000211", "000311"),
    "2": ("211000", "211000", "211000", "000211", "000211", "000211"),
    "2a": ("111000", "111000", "111000", "000111", "000111", "000111"),
    "2b": ("111000", "111000", "110000", "000111", "000111", "000110"),
    "2c": ("110000", "110000", "110000", "000110", "000110", "000110"),
    "2d": ("110000", "100000", "100000", "000110", "000100", "000100"),
    "2e": ("211000", "211000", "210000", "000211", "000211", "000200"),
    "3": ("111000", "211000", "211000", "000211", "000111", "000111"),
    "4": ("210000", "210000", "210000", "000210", "000210", "000210"),
    "4a": ("210000", "210000", "200000", "000210", "000210", "000010"),
    "5": ("111000", "111000", "101000", "000111", "000111", "000101"),
    "6": ("110000", "110000", "110000", "000110", "000110", "000110"),
    "6a": ("110000", "110000", "100000", "000110", "000110", "000100"),
    "6b": ("110000", "100000", "100000", "000110", "000100", "000100"),
    "7": ("100000", "101000", "101000", "000100", "000101", "000100"),
    "7a": ("110000", "100000", "100000", "000110", "000100", "000100"),
    "7b": ("110000", "110000", "110000", "000110", "000110", "000110"),
    "8": ("101000", "101000", "101000", "000101", "000101", "000101"),
    "8a": ("101000", "101000", "101000", "000101", "000101", "000100"),
    "8b": ("101000", "101000", "100000", "000101", "000101", "000100"),
    "9": ("110000", "100000", "100000", "000110", "000100", "000100"),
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


def permutation(link, codes=CODES):
    """Apply the one-based equations in A2-1.2.4.3 separately to each block."""
    k1, k2, primes, _, _ = codes[link]
    for block in range({28: 4, 34: 2}.get(link, 1)):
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

    if tail_pattern is None:
        return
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


def encoder_stages(link, bits, codes=CODES):
    if link in UNCODED:
        if len(bits) != UNCODED[link]:
            raise ValueError(f"Wrong information length on Link {link}")
        permuted = []
        coded = bits + [0] * 10
    else:
        indices = list(permutation(link, codes))
        if sorted(indices) != list(range(len(bits))):
            raise ValueError(f"Invalid permutation or information length on Link {link}")
        permuted = [bits[i] for i in indices]
        k1, k2, _, pattern, tail = codes[link]
        size = k1 * k2
        coded = []
        for start in range(0, len(bits), size):
            stop = start + size
            coded.extend(encode(bits[start:stop], permuted[start:stop], pattern, tail))
        if link == 19:
            coded.extend([0] * 8)  # Modeling convention for the Table 8 fill.
    return permuted, coded


def stages(link, bits):
    permuted, coded = encoder_stages(link, bits)
    header = []
    if link in HEADER_LINKS:
        training = "1" + "1111100110101" + "0000011001010"
        header = list(map(int, "".join(bit * 2 for bit in training) + f"{HEADER_WORDS[link]:032b}"))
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


def followup(stream, link):
    line = next(stream, "")
    if not line.startswith(f"burst {link} "):
        raise ValueError(f"Expected a follow-up burst on Link {link}")
    fields = line.split()[2:]
    check_burst(link, fields)
    return fields


def check_asm_pair(link, before, after):
    # One bit changes after CRC generation. Check its position on each
    # encoder branch as well as the full stage comparisons in check_burst.
    for label, original, changed, position in (
            ("information", before[0], after[0], 100),
            ("interleaver", before[1], after[1], list(permutation(link)).index(100))):
        delta = [i for i, (a, b) in enumerate(zip(original, changed, strict=True)) if a != b]
        if delta != [position]:
            raise ValueError(f"Link {link} {label} changes at {delta}, expected [{position}]")
    tail = 11 if link == 4 else 10  # Table 6, patterns 8a and 8b
    if before[2][-tail:] == after[2][-tail:]:
        raise ValueError(f"Link {link} perturbation did not change the termination bits")


def check_tail_order(stream, link, positions):
    # Each one-hot input gives a different pair of constituent states.
    # Test the concatenated clock outputs because the widths are unequal.
    pattern = CODES[link][-1]
    widths = [sum(map(int, clock)) for clock in TAIL_PATTERNS[pattern]]
    orders = list(permutations(range(6)))
    for position in positions:
        information, _, coded, _ = followup(stream, link)
        compare(f"Link {link} probe {position}", information,
                (int(i == position) for i in range(len(information))))
        tail = coded[-sum(widths):]
        clocks = []
        offset = 0
        for width in widths:
            clocks.append(tail[offset:offset + width])
            offset += width
        orders = [order for order in orders if "".join(clocks[i] for i in order) == tail]
    if len(orders) != 1:
        raise ValueError(f"Table 6 pattern {pattern} admits {len(orders)} clock orders")


def check_link28_block_isolation(stream):
    size = 16 * 330
    blocks = [[int(i == position) for i in range(size)]
              for position in (5279, 5278, 5277, 5276)]
    forward = followup(stream, 28)
    reverse = followup(stream, 28)
    for label, fields, ordered in (("forward", forward, blocks),
                                   ("reverse", reverse, reversed(blocks))):
        compare(f"Link 28 {label} isolation information", fields[0],
                (bit for block in ordered for bit in block))

    # Each encoder block terminates independently; scrambling runs across all four.
    for stage, index in (("interleaver", 1), ("encoder", 2)):
        width = len(forward[index]) // 4
        for block in range(4):
            compare(f"Link 28 {stage} block {block} isolation",
                    reverse[index][block * width:(block + 1) * width],
                    forward[index][(3 - block) * width:(4 - block) * width])


def check_headers(stream, reference):
    for link in range(64):
        fields = next(stream, "").split()
        if len(fields) != 4 or fields[:2] != ["header", str(link)]:
            raise ValueError(f"Expected header record for Link {link}")
        unmasked = [sum(int(row[column]) * int(bit)
                        for row, bit in zip(HEADER_ROWS, f"{link:06b}")) % 2
                    for column in range(32)]
        compare(f"Link {link} Table 2 unmasked header", fields[2], unmasked)
        observed_mask = "".join(str(int(a) ^ int(b)) for a, b in zip(fields[2], fields[3], strict=True))
        compare(f"Link {link} scrambling mask", observed_mask, HEADER_MASK)
        compare(f"Link {link} Table 3 word", fields[3], f"{HEADER_WORDS[link]:032b}")
        if link in HEADER_LINKS:
            # The doubled training sequence precedes the 32-bit Link ID.
            compare(f"Link {link} mapped departure header",
                    reference[link][3][54:86], fields[3])


def constituent_trace(bits):
    """Figure 8 transfer functions, evaluated as GF(2) recurrences."""
    # M.2092-2 A2-1.2.4.2: n0=1+D+D^3, n1=n0+D^2,
    # d=1+D^2+D^3. Histories are newest first. The separate
    # inverse-denominator history describes the physical register state.
    xhist = [0, 0, 0]
    yhist = [[0, 0, 0], [0, 0, 0]]
    register = [0, 0, 0]
    for bit in (*bits, None, None, None):
        termination = bit is None
        x = register[1] ^ register[2] if termination else bit
        inputs = [x, *xhist]
        outputs = []
        for numerator, history in zip(((0, 1, 3), (0, 1, 2, 3)), yhist):
            y = history[1] ^ history[2]
            for delay in numerator:
                y ^= inputs[delay]
            outputs.append(y)
            history[:] = [y, *history[:2]]
        internal = x ^ register[1] ^ register[2]
        register[:] = [internal, *register[:2]]
        xhist[:] = [x, *xhist[:2]]
        yield (int(termination), x, *outputs, *register)
    if any(register):
        raise ValueError("Constituent did not terminate")


def check_turbo(stream, reference):
    distinct_tails = set()
    for link in sorted(CODES):
        fields = next(stream, "").split()
        if len(fields) != 3 or fields[:2] != ["turbo", str(link)]:
            raise ValueError(f"Expected turbo record for Link {link}")
        bits = list(map(int, reference[link][0]))
        interleaved = [bits[i] for i in permutation(link)]
        size = CODES[link][0] * CODES[link][1]
        expected = []
        transitions = [set(), set()]
        for start in range(0, len(bits), size):
            branches = (constituent_trace(bits[start:start + size]),
                        constituent_trace(interleaved[start:start + size]))
            state = [(0, 0, 0), (0, 0, 0)]
            for _ in range(size):
                for branch, events in enumerate(branches):
                    event = next(events)
                    # feedback selector, systematic bit, two parities, three delays
                    transitions[branch].add((state[branch], event[1]))
                    state[branch] = event[4:]
                    expected.extend((branch, *event))
            if all(map(any, state)) and state[0] != state[1]:
                distinct_tails.add(link)
            for branch, events in enumerate(branches):
                for event in events:
                    expected.extend((branch, *event))
        if any(len(seen) != 16 for seen in transitions):
            raise ValueError(f"Link {link} lacks full state and input coverage")
        compare(f"Link {link} turbo trace", fields[2], expected)
    # Terrestrial ASM and satellite VDE controls must expose swapped tails.
    if not {5, 21} <= distinct_tails:
        raise ValueError("Expected distinct nonzero states before termination on Links 5 and 21")


def check_followups(stream, reference):
    for index, link in enumerate((1, 1, 2, 3, 4, 5, 6, 7, 20)):
        fields = followup(stream, link)
        if 4 <= link <= 7:
            check_asm_pair(link, reference[link], fields)
        elif (fields[0] == reference[link][0]) != (index == 1):
            raise ValueError(f"Unexpected follow-up information word on Link {link}")
    check_tail_order(stream, 5, (0, 1, 2, 3, 4, 5))
    check_tail_order(stream, 32, (0, 1, 2, 3, 4, 10))
    check_link28_block_isolation(stream)
    check_headers(stream, reference)
    check_turbo(stream, reference)
    if next(stream, None) is not None:
        raise ValueError("Unexpected extra follow-up burst")


def check(stream):
    reference = {}
    pending = {("burst", link, 0) for link in UNCODED.keys() | CODES.keys()}
    pending.add(("zero", 28, 0))
    lengths = {link: len(list(permutation(link))) for link in CODES}
    for link, length in lengths.items():
        width = (length - 1).bit_length()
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
            _, observed, coded = fields
            # Reconstruct the binary labels before interleaving. The same
            # labels also exercise Table 4's data and termination choices.
            bits = [int(bool(i & mask)) for i in range(lengths[link])]
            expected, punctured = encoder_stages(link, bits)
            compare(f"Link {link} position mask {mask}", observed, expected)
            compare(f"Link {link} coded mask {mask}", coded, punctured)
        elif kind == "zero":
            before, after = fields
            compare("Zero block before scrambling", before, [0] * 84544)
            compare("Link 28 scrambler", after, scramble([0] * 84544))
        else:
            check_burst(link, fields)
            reference[link] = fields
    if pending:
        raise ValueError(f"Missing records {sorted(pending)}")
    return reference


def check_tails(stream):
    """Check every Table 6 row against ordered active-branch basis vectors."""
    for pattern_id, clocks in TAIL_PATTERNS.items():
        for probe in range(20):
            fields = next(stream, "").split()
            label = f"Table 6 pattern {pattern_id} probe {probe}"
            if len(fields) != 4 or fields[:2] != ["tail", pattern_id]:
                raise ValueError(f"{label}: expected tail record")
            inputs = ("0" * probe + "1" + "0" * (17 - probe)
                      if probe < 18 else str(probe - 18) * 18)
            if fields[2] != inputs:
                raise ValueError(f"{label}: expected input {inputs}")
            expected = []
            for clock, pattern in enumerate(clocks):
                active = pattern[:3] if clock < 3 else pattern[3:]
                for bit, copies in zip(inputs[3 * clock:3 * clock + 3], active):
                    expected.extend(bit * int(copies))
            compare(label, fields[3], expected)
    if next(stream, None) is not None:
        raise ValueError("Unexpected extra tail record")


def check_boundaries(stream):
    """Check direct Table 4 profiles and independently terminated block boundaries."""
    for link in (33, 34):
        k1, k2, _, _, _ = BOUNDARY_CODES[link]
        block_size = k1 * k2
        blocks = 1 if link == 33 else 2
        coded_width = 12855 if link == 33 else 12480
        baseline = None
        for variant in range(3):
            fields = next(stream, "").split()
            label = f"Link {link} boundary variant {variant}"
            if len(fields) != 6 or fields[:3] != ["boundary", str(link), str(variant)]:
                raise ValueError(f"{label}: expected ordered boundary record")
            information, interleaved, coded = fields[3:]
            bits = [int(bit) for i in range(block_size * blocks // 8)
                    for bit in f"{(0x35 + 73 * i + i // 7) % 256:08b}"]
            if variant:
                position = block_size - 1 if variant == 1 else block_size * (blocks - 1)
                bits[position] ^= 1
            compare(f"{label} information", information, bits)
            expected_interleaved, expected_coded = encoder_stages(link, bits, BOUNDARY_CODES)
            if len(expected_coded) != coded_width * blocks:
                raise ValueError(f"{label}: incorrect reference block boundaries")
            compare(f"{label} interleaver", interleaved, expected_interleaved)
            compare(f"{label} encoder", coded, expected_coded)
            if baseline is None:
                baseline = (information, interleaved, coded)
            elif blocks == 2:
                changed_block = 0 if variant == 1 else 1
                for name, old, new, width in zip(
                        ("information", "interleaver", "encoder"), baseline,
                        (information, interleaved, coded), (block_size, block_size, coded_width)):
                    unchanged = 1 - changed_block
                    start = unchanged * width
                    if old[start:start + width] != new[start:start + width]:
                        raise ValueError(f"{label}: {name} leaked into block {unchanged}")
                    start = changed_block * width
                    if old[start:start + width] == new[start:start + width]:
                        raise ValueError(f"{label}: {name} did not change block {changed_block}")
    if next(stream, None) is not None:
        raise ValueError("Unexpected extra boundary record")


def fnv1a64(bits):
    fingerprint = 14695981039346656037
    for bit in bits:
        fingerprint = ((fingerprint ^ bit) * 1099511628211) & ((1 << 64) - 1)
    return fingerprint


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", type=argparse.FileType("r"))
    parser.add_argument("--followups", type=argparse.FileType("r"))
    parser.add_argument("--tails", type=argparse.FileType("r"))
    parser.add_argument("--boundaries", type=argparse.FileType("r"))
    args = parser.parse_args()
    if args.followups and not args.check:
        parser.error("--followups requires --check")
    if args.boundaries:
        check_boundaries(args.boundaries)
    if args.tails:
        check_tails(args.tails)
    if args.check:
        reference = check(args.check)
        if args.followups:
            check_followups(args.followups, reference)
        return
    if args.tails or args.boundaries:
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
