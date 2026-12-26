#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Read the actual LTP exchanges on the sensor's PPP interface independently of the model."""
import argparse
from dataclasses import dataclass
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/maritime"))
from harbour_services import expected, require, simulate

SENDER = "sensor.app[0].ltp"
SINK = "sink.app[0].ltp"
APP = "sink.app[0].endpoint"


@dataclass
class Frame:
    ns: int
    session: int
    kind: int
    fields: tuple
    data: bytes


def decode(ns, wire):
    # RFC 5326 §§3.1–3.2. Decode just this profile and reject unexpected
    # extensions, direction, surplus bytes, and non-canonical SDNVs.
    kind = wire[0]
    pos = 1

    def read():
        nonlocal pos
        value = 0
        require(wire[pos] != 128, "Padded SDNV")
        for _ in range(5):
            byte = wire[pos]
            pos += 1
            value = value * 128 + (byte & 127)
            if byte < 128:
                return value
        raise ValueError("Oversized SDNV")

    require(read() == 1, "Wrong engine")
    session = read()
    require(session and wire[pos] == 0, "Session or extension count")
    pos += 1
    count = {0: 3, 1: 5, 3: 5, 8: 5, 9: 1, 12: 1, 13: 0, 14: 1, 15: 0}[kind]
    fields = tuple(read() for _ in range(count))
    if kind == 8:
        fields += tuple(read() for _ in range(2 * fields[4]))
    require(len(wire) - pos == (fields[2] if kind <= 3 else 0), "Data length or trailing control bytes")
    return Frame(ns, session, kind, fields, wire[pos:])


def frames(path):
    with path.open("rb") as stream:
        header = stream.read(24)
        require(header[:4] == bytes.fromhex("4d3cb2a1") and int.from_bytes(header[20:], "little") == 204,
                "Expected nanosecond PPP_WITH_DIR capture")
        while record := stream.read(16):
            seconds, nanos, size, total = struct.unpack("<IIII", record)
            frame = stream.read(size)
            # INET's PPP serializer uses a 5-byte prefix and 2-byte FCS.
            require(size == total == len(frame) and frame[:6] == bytes.fromhex("7eff03002145")
                    and frame[14] == 17, "Expected untruncated PPP IPv4/UDP")
            src, dst, length = struct.unpack("!HHH", frame[25:31])
            require(src == dst == 1113 and length == size - 27, "UDP envelope")
            observed = decode(seconds * 10**9 + nanos, frame[33:-2])
            require(frame[20] == (2 if observed.kind in (8, 13, 14) else 1), "Wrong LTP direction")
            yield observed


def check_block(trace, size, holes, case):
    count = (size + 15) // 16
    initial = trace[:count]
    cp = initial[-1].fields[3]
    require(cp > 0, "Zero checkpoint")
    for index, frame in enumerate(initial):
        final = index == count - 1
        fields = (1, index * 16, min(size - index * 16, 16)) + ((cp, 0) if final else ())
        require(frame.kind == (3 if final else 0) and frame.fields == fields, "Wrong initial segment")
    report = trace[count].fields[0]
    # The first report's claims must exclude precisely the frames exposed
    # to the two independently timed channel disturbances.
    claims = {(): (1, 0, size), (16,): (2, 0, 16, 32, size - 32),
              (16, 48): (3, 0, 16, 32, 16, 64, size - 64)}[holes]
    require(report > 0 and trace[count].kind == 8 and
            trace[count].fields == (report, cp, size, 0) + claims, "Wrong report scope or claims")
    if case == "CancelReport":
        require([(f.kind, f.fields) for f in trace[count + 1:]] == [(14, (2,)), (15, ())],
                "Missing receiver cancellation exchange")
        return
    ack = trace[count + 1]
    require(ack.kind == 9 and ack.fields == (report,), "Missing report acknowledgement")
    tail = trace[count + 2:]
    if case in ("CancelRepair", "CancelRetry"):
        retries = 2 if case == "CancelRetry" else 1
        require([(f.kind, f.fields) for f in tail] == [(12, (5,))] * retries + [(13, ())],
                "Wrong repair cancellation or retry")
    elif holes:
        require(len(tail) == len(holes) + 2, "Unexpected repair traffic")
        for offset, frame in zip(holes, tail):
            final = offset == holes[-1]
            extra = (cp + 1, report) if final else ()
            require(frame.kind == (1 if final else 0) and frame.fields == (1, offset, 16) + extra and
                    frame.data == initial[offset // 16].data, "Repair changed data or repeated known bytes")
        upper = holes[-1] + 16
        require([(f.kind, f.fields) for f in tail[-2:]] ==
                [(8, (report + 1, cp + 1, upper, 0, 1, 0, upper)), (9, (report + 1,))],
                "Secondary report did not cover the repaired prefix")
    else:
        require(not tail, "Unexpected traffic after full claim")


def exercise(folder, mode, case):
    data = simulate(folder, mode, "maritimeltp", case, "omnetpp.ini", 15)
    packets = list(frames(folder / case / "sensor.pcap"))
    sessions = {}
    for packet in packets:
        sessions.setdefault(packet.session, []).append(packet)
    paired = case == "ConcurrentRepair"
    lost = case in ("Repair", "CancelRepair", "CancelRetry", "Reordered")
    cancelled = case in ("CancelRepair", "CancelRetry")
    count = 2 if paired else 1
    require(len(sessions) == count, "Session count")
    first = next(iter(sessions.values()))
    holes = (16, 48) if paired else (16,) if lost else ()
    check_block(first, 87 if paired else 59, holes, case)
    if paired:
        second = list(sessions.values())[1]
        check_block(second, 87, (), case)
        require(second[5].ns < first[6].ns and second[-1].ns < first[-1].ns,
                "Transfer sessions did not overlap and complete independently")
        expected(data, APP, reconstructedBytes=47, receivedSymbolMask=3, recoverySymbolMask=3)
    for module in (SENDER, SINK):
        expected(data, module, ltpSessions=count, ltpIgnored=0, ltpSocketErrors=0)
    expected(data, SENDER, ltpCancelled=int(cancelled), ltpConfirmed=count - cancelled,
             ltpDuplicateBlockBytes=0 if cancelled else len(holes) * 16,
             ltpCancelSent=int(cancelled) + (case == "CancelRetry"), ltpCancelAcks=int(cancelled))
    aborted = cancelled or case == "CancelReport"
    expected(data, SINK, ltpDelivered=count - cancelled, ltpConfirmed=count - aborted,
             ltpCancelled=int(aborted), ltpCancelSent=int(case == "CancelReport"),
             ltpCancelAcks=int(case == "CancelReport"))
    delivery = data.get(APP + ".deliveredAtNs")
    if cancelled:
        require(delivery is None, "Partial block reached BP")
    elif case == "Reordered":
        require(delivery == 2140992000 and delivery < first[4].ns, "Late segment did not precede the repair")
    elif case == "ThreeOutages":
        require((first[0].ns, first[4].ns, first[5].ns) == (3000496000, 5100464000, 7000384000),
                "Data, report or acknowledgement crossed a closed contact")
        for module in (SENDER, SINK):
            require(abs(data[module + ".ltpSuspendedSeconds"] - 1.95) < 1e-9, "Wrong pause duration")
        require(delivery == 3101992000, "Data waited for reverse contact")
    elif case == "BriefOutage":
        require(delivery == 2101992000 and first[4].ns == 2202456000
                and abs(data[SENDER + ".ltpSuspendedSeconds"] - 0.06) < 1e-9,
                "Outage before the nominal reply changed its arrival")
    else:
        require(delivery == (first[-3].ns if holes else first[3].ns) + 100000000,
                "Delivery does not match last required transmission")
    print(case, len(packets), "PPP frames,", count, "session(s), delivery ns", delivery, flush=True)


def replay(folder, mode, node, records, *options):
    destination = "sensor" if node == "sink" else "sink"
    peer = folder / node
    peer.mkdir()
    capture = peer / "in.pcap"
    with capture.open("wb") as stream:
        stream.write(struct.pack("<IHHIIII", 0xa1b2c3d4, 2, 4, 0, 0, 65535, 147))
        for ms, text in records:
            wire = bytes.fromhex(text)
            stream.write(struct.pack("<IIII", ms // 1000, ms % 1000 * 1000, len(wire), len(wire)))
            stream.write(wire)
    app = f"--*.{node}.app[1]"
    data = simulate(peer, mode, "maritimeltp", "Segmented", "omnetpp.ini", 15,
                    f"--*.{node}.app[0].ltp.port=2222", f"--*.{node}.numApps=2",
                    app + '.typename="UdpApp"',
                    app + '.source.typename="PcapFilePacketProducer"',
                    app + '.source.packetNameFormat="Control"',
                    app + ".source.packetLength=0B",
                    app + f'.source.filename="{capture}"',
                    app + ".io.localPort=1113", app + ".io.destPort=1113",
                    app + f'.io.destAddress="{destination}"', *options)
    return data, list(frames(peer / "Segmented/sensor.pcap"))


def scripted_peer(folder, mode):
    # Independent LINKTYPE_USER0 payloads for run 0, seed 1. The checks
    # below pin the generated sender session and checkpoint to these bytes.
    stamp = "01 86d687e826 00"
    report = f"08 {stamp} 01 87fa9e816c 3b 00 02"
    records = [
        (1000, "0e 01 07 00 02"),  # Unknown CR before the offer.
        (1200, "08 01 08 00 01 01 01 00 01 00 01"),  # Unknown RS.
        (2100, report + " 00 10 10 2b"),  # Adjacent claims are forbidden.
        (2300, report + " 00 10 31 0a"),  # Omits the first octet of the triggering checkpoint.
        (4000, f"0e {stamp} 02"),  # CR crosses the local CS.
        (16000, "0e 01 07 00 02"),  # INET 4.8 reads ahead beyond the horizon.
    ]
    data, packets = replay(folder, mode, "sink", records, "--*.sensor.app[0].ltp.maxRetries=1",
                           """--*.sensor.app[0].ltp.outages=xml("<outages><gap start='1.02s' end='1.45s'/></outages>")""")
    require([(f.session, f.kind) for f in packets[:4]] == [(7, 14), (8, 8), (7, 15), (8, 9)]
            and packets[2].ns == 1450312000 and packets[3].fields == (1,), "Early control exchange")
    rest = packets[4:]
    require(all(f.session == 1791095846 for f in rest) and rest[0].ns == 2000496000
            and [f.kind for f in rest] == [0, 0, 0, 3, 8, 8, 3, 12, 14, 15], "Offer lost or invalid repair")
    require(rest[3].fields == rest[6].fields == (1, 48, 11, 2135392492, 0)
            and rest[3].data == rest[6].data and rest[7].fields == (2,), "CP retry or cancellation")
    expected(data, SENDER, ltpSessions=1, ltpIgnored=2, ltpAttempts=2, ltpConfirmed=0,
             ltpCancelled=1, ltpCancelSent=1, ltpCancelAcks=0, ltpDuplicateBlockBytes=11)
    print("Scripted peer: two invalid reports rejected and crossed cancellation closed", flush=True)


def scripted_sender(folder, mode):
    # The second checkpoint has the same serial and matching overlap,
    # but begins one byte later. Only the exact replay may repeat the RS.
    cp = "03 01 07 00 01 30 0b 09 00 01 02 03 04 05 06 07 08 09 0a 0b"
    records = [
        (2000, cp),
        (2300, "03 01 07 00 01 31 0a 09 00 02 03 04 05 06 07 08 09 0a 0b"),
        (2600, cp),
        (2900, "0c 01 07 00 00"),
        (16000, cp),
    ]
    data, packets = replay(folder, mode, "sensor", records, "--*.sensor.app[0].ltp.startTime=16s")
    require([p.kind for p in packets] == [3, 8, 3, 3, 8, 12, 13] and all(p.session == 7 for p in packets),
            "Inconsistent duplicate triggered a retry")
    require(packets[1].fields == packets[4].fields and packets[1].fields[1:] == (9, 59, 0, 1, 48, 11),
            "Repeated report must claim only the final 11 bytes")
    expected(data, SINK, ltpSessions=1, ltpIgnored=1, ltpRepeatedCheckpoints=1,
             ltpAttempts=2, ltpDelivered=0, ltpConfirmed=0, ltpCancelled=1)
    print("Scripted sender: only an identical checkpoint triggered another report", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    folder = Path(tempfile.mkdtemp(prefix="ardora-ltp-"))
    print(folder, flush=True)
    for case in ("Segmented", "Repair", "ConcurrentRepair", "Reordered", "ThreeOutages", "BriefOutage",
                 "CancelRepair", "CancelReport", "CancelRetry"):
        exercise(folder, args.mode, case)
    scripted_peer(folder, args.mode)
    scripted_sender(folder, args.mode)


if __name__ == "__main__":
    main()
