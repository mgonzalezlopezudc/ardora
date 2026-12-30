#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compute terrestrial M.2092-2 mapped-burst fingerprints from complete information blocks."""

import sys


# Tables 3 and 4: Link ID, partition, interleaver primes, puncturing, and tail.
LINKS = {
    11: ("11101101001011101100001001111100", 2, 216,
         (127, 191, 241, 5, 83, 109, 107, 179), 6, "6a", 0),
    17: ("10000111001101110010010011100101", 6, 312,
         (211, 61, 227, 239, 181, 79, 73, 193), 6, "6a", 0),
    19: ("10001111010010000010010000011010", 16, 351,
         (137, 101, 223, 41, 67, 131, 61, 47), 8, "8", 8),
}

# Tables 5 and 6: order within a clock is X, Y0, Y1, X', Y'0, Y'1.
DATA_PATTERNS = {
    6: ("110000", "100010"),
    8: ("101000", "100000", "100000", "100000", "100000", "100001"),
}
TAIL_PATTERNS = {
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


def burst_bits(link_id, information):
    link_word, k1, k2, primes, puncturing, tail_pattern, fill = LINKS[link_id]
    input_bits = [int(bit) for byte in information for bit in f"{byte:08b}"]
    if len(input_bits) != k1 * k2:
        raise ValueError(f"Link {link_id} requires {k1*k2//8} information bytes through CRC")

    first = second = (0, 0, 0)
    coded = []
    data_pattern = DATA_PATTERNS[puncturing]
    for s, bit in enumerate(input_bits):
        m = s % 2
        i, j = divmod(s // 2, k2)
        t = (19 * i + 1) % (k1 // 2)
        c = (primes[t % 8] * j + 21 * m) % k2
        source_index = 2 * (t + c * (k1 // 2) + 1) - m - 1
        first, a = step(first, bit)
        second, b = step(second, input_bits[source_index])
        pattern = data_pattern[s % len(data_pattern)]
        coded.extend(value for keep, value in zip(pattern, a + b) if keep == "1")

    for clock, pattern in enumerate(TAIL_PATTERNS[tail_pattern]):
        if clock < 3:
            first, a = step(first, None)
            b = (0, 0, 0)
        else:
            second, b = step(second, None)
            a = (0, 0, 0)
        coded.extend(value for keep, value in zip(pattern, a + b) if keep == "1")
    assert first == second == (0, 0, 0)

    # Table 8 gives eight Link 19 channel-fill bits. This reference applies
    # the model convention of zero fill after FEC and before scrambling.
    coded.extend([0] * fill)
    training = "1" + "1111100110101" + "0000011001010"
    yield from (int(bit) for training_bit in training for bit in training_bit * 2)
    yield from map(int, link_word)
    yield from scramble(coded)


def fnv1a64(bits):
    fingerprint = 14695981039346656037
    for bit in bits:
        fingerprint = ((fingerprint ^ bit) * 1099511628211) & ((1 << 64) - 1)
    return fingerprint


def main():
    for line in sys.stdin:
        if not line.strip():
            continue
        link_text, information = line.split()
        link_id = int(link_text)
        print(f"{link_id} {fnv1a64(burst_bits(link_id, bytes.fromhex(information))):016x}")


if __name__ == "__main__":
    main()
