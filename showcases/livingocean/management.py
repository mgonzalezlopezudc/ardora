# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compile one endpoint's short CoAP request trace into OceanManager commands."""
import argparse
import struct

OC = struct.Struct(">3sBII")


def parse_request(data):
    """RFC 7252 subset with one short Uri-Path and optional text/plain format."""
    if len(data) < 5 or data[0] >> 4 != 4:
        raise ValueError("Expected a version 1 Confirmable request")
    token_length = data[0] & 15
    options = data[4 + token_length:]
    if token_length > 8 or not options or options[0] not in (0xb6, 0xbb):
        raise ValueError("Expected one Uri-Path option after a valid token")
    length = options[0] & 15
    if len(options) < length + 1:
        raise ValueError("Truncated Uri-Path")
    path = options[1:1 + length]
    rest = options[1 + length:]
    message_id = int.from_bytes(data[2:4], "big")
    if data[1] == 1 and path == b"status" and not rest:
        return message_id, 1, 0
    if data[1] != 3 or path not in (b"status", b"interval-ms"):
        raise ValueError("Unsupported method or resource")
    # Content-Format 12 follows Uri-Path 11. Accept uint zero with leading zeroes.
    options, marker, payload = rest.partition(b"\xff")
    if options not in (b"\x10", b"\x11\x00", b"\x12\x00\x00") or not marker:
        raise ValueError("PUT requires text/plain and a payload")
    if not payload.isdigit() or len(payload) > 7 or not 1 <= int(payload) <= 3600000:
        raise ValueError("Expected 1..3600000 ms as at most seven ASCII digits")
    # The agent explicitly refuses writes to read-only status.
    return message_id, 8 if path == b"status" else 2, int(payload)


def translate(requests):
    """Allocate local transaction IDs in arrival order, ignoring exact retransmissions."""
    seen = {}
    packets = []
    for data in requests:
        mid, op, value = parse_request(data)
        if mid in seen:
            if data != seen[mid]:
                raise ValueError("Conflicting CoAP message ID in a single exchange lifetime")
            continue
        seen[mid] = data
        packets.append(OC.pack(b"OC\x01", op, len(seen), value))
    if not packets:
        raise ValueError("Empty CoAP trace")
    return packets


def commands(requests):
    return "  ".join(f"{op} {transaction} {value}"
                     for _, op, transaction, value in map(OC.unpack, translate(requests)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request", nargs="+", type=bytes.fromhex, help="CoAP UDP payload in hex")
    args = parser.parse_args()
    try:
        print(commands(args.request))
    except ValueError as exc:
        parser.error(str(exc))
