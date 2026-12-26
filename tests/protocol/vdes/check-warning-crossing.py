# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the real WarningPassage configurations at the RF and application boundaries."""
from collections import defaultdict
from pathlib import Path
from struct import pack
import subprocess
import sys

WEST, EAST, SHIP = 2240001, 2240002, 224990081
PS = 10**12
DATA = Path(__file__).resolve().parents[3] / "showcases/maritimeservices"
ISSUE = (DATA / "issue.gml").read_bytes()
CANCEL = (DATA / "cancel.gml").read_bytes()
QUERY = b"ARDORA GET S124"

# Socket request IDs in expected grant order. In the 13 s runs the
# remaining two requests expire before the next lane becomes available.
GRANTS = {
    "Congested": (1, 2, 3, 4),
    "Priority": (1, 4, 2, 3),
    "CongestedDeadline": (1, 2),
    "PriorityDeadline": (1, 4),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def boundary(frame, slot):
    # Simulation starts on a UTC minute. Round the absolute slot once.
    return ((90 * frame + slot) * 2 * PS + 37) // 75


def block(body):
    # Link ID 17 prefixes the information block and lies outside its CRC.
    padded = body.ljust(230, bytes([81]))
    crc = 0xffffffff
    for byte in padded:
        crc ^= byte << 24
        for _ in range(8):
            crc = ((crc << 1) ^ (0x04c11db7 if crc & 0x80000000 else 0)) & 0xffffffff
    return bytes([17]) + padded + pack("!I", crc)


class Passage:
    def __init__(self, case, log):
        require(len(ISSUE) == 2054 and len(CANCEL) == 2383, "Unexpected reference dataset sizes")
        self.case = case
        self.transmissions = {}
        self.arrivals = {}
        self.observed = defaultdict(list)
        self.expected = defaultdict(list)
        for line in log.splitlines():
            if not line.startswith("CROSS "):
                continue
            _, stamp, event, node, *values = line.split()
            time = int(stamp)
            station = int(node)
            if event == "tx":
                require(time not in self.transmissions, f"{case}: simultaneous terrestrial bursts")
                board, end, raw = values
                self.transmissions[time] = (station, int(board), int(end), bytes.fromhex(raw))
            elif event == "rx":
                error, raw = values
                # Both other radios may hear the burst. Match the addressed peer below.
                start = boundary(0, time * 75 // (2 * PS))
                key = (station, start)
                require(key not in self.arrivals, f"{case}: duplicate reception at {station}, {start}")
                self.arrivals[key] = (time, int(error), bytes.fromhex(raw))
            else:
                self.observed[event].append((time, station, *values))

    def expect(self, event, time, station, *fields):
        self.expected[event].append((time, station, *map(str, fields)))

    def burst(self, frame, slot, source, destination, body):
        start = boundary(frame, slot)
        label = f"{self.case}: frame {frame}, slot {slot}, message {body[0]}"
        # The final Earlier reply uses an existing assignment in the part
        # of frame 161 after west ceases to apply but before east takes over.
        selected = WEST if frame < 162 else EAST
        if (frame, slot) == (161, 85):
            selected = 0
        end = start + 1984 * PS // 76800
        wire = block(body)
        require(self.transmissions.pop(start, None) == (source, selected, end, wire),
                f"{label}: wrong sender, bulletin, timing or block bytes")
        # On this fixed clear channel the other shore or ship also
        # overhears the burst. Only the addressed socket may deliver it.
        times = {}
        for peer in (WEST, EAST, SHIP):
            if peer != source:
                arrival, error, raw = self.arrivals.pop((peer, start), (0, 1, None))
                require(not error and raw == wire and end < arrival < boundary(frame, slot + 1),
                        f"{label}: missing or damaged reception at {peer}")
                times[peer] = arrival
        return times[destination]

    def acknowledgement(self, frame, slot, src, dest):
        # Three empty NACK masks. This run reports maximum quality for
        # downlink data and zero for the short request.
        quality = 255 if src == SHIP else 0
        return self.burst(frame, slot, src, dest, pack("!BHIIBHHHBBB", 13, 21, src, dest, 0,
                                                       0, 0, 0, quality, 0, 0))

    def downlink(self, provider, request, submitted, frame, slot, data, active=None, missed=False,
                 sequence=None, mode=3):
        self.expect("submit", submitted, provider, request, SHIP, mode, data.hex())
        lane = 1 if provider == WEST else 3
        channel = 2 * lane + 1
        announce = pack("!BHIIIIBI", 90, 24, provider, provider, SHIP, SHIP, 0, 2)
        grant = pack("!BHIIBBBBBB", 4, 17, provider, SHIP, channel, channel + 1, 17, 1, 0, 0)
        # The provider assigns sequence numbers at grant time. Socket
        # request IDs instead follow submission order, even under load.
        if sequence is None:
            sequence = request - 1
        segment = pack("!HH", sequence, len(data)) + data
        parts = [segment[i:i + 215] for i in range(0, len(segment), 215)]
        for attempt in range(2 if missed else 1):
            grant_frame = frame + 2 * attempt
            self.burst(grant_frame, slot, provider, SHIP, (b"" if attempt else announce) + grant)
            for i, part in enumerate(parts):
                kind = 74 if i == 0 else 76 if i == len(parts) - 1 else 75
                positions = (i + 1, i) if kind == 75 else (i, 0)
                header = pack("!BHIBIBBB", kind, 15 + len(part), provider, 0, SHIP, len(parts), *positions)
                arrival = self.burst(grant_frame + 1, lane + 6 * i, provider, SHIP, header + part)
        if missed:
            # The ship heard both groups under the new controller. Neither
            # may reach the socket or provoke a reply to the old station.
            self.expect("result", boundary(frame + 4, 0) + PS // 1000, provider, request, 8)
            return
        self.expect("segment", arrival, SHIP, provider, SHIP, sequence, data.hex())
        if active is not None:
            self.expect("active", arrival, SHIP, active)
        ack = self.acknowledgement(frame + 1, lane + 84, SHIP, provider)
        self.expect("result", ack, provider, request, 0)

    def query(self, automatic):
        frame = 164 if automatic else 198
        self.expect("submit", boundary(162, 0) if automatic else 470 * PS, SHIP, 1, EAST, 1, QUERY.hex())
        short = pack("!BHIBIB", 92, 13 + len(QUERY), SHIP, 0, EAST, 0) + QUERY
        received = self.burst(frame, 18, SHIP, EAST, short)
        self.expect("query", received, EAST, SHIP, EAST, 92, QUERY.hex())
        ack = self.acknowledgement(frame, 72, EAST, SHIP)
        self.expect("result", ack, SHIP, 1, 0)
        return received

    def congested(self):
        received = self.query(True)
        submitted = {1: 389 * PS, 2: 391 * PS, 3: 392 * PS, 4: received}
        order = GRANTS[self.case]
        for request, time in submitted.items():
            reply = request == 4
            data = CANCEL if reply else ISSUE
            mode = 5 if reply and self.case.startswith("Priority") else 3
            if request in order:
                sequence = order.index(request)
                # Lane 3 carries data in the next frame and stays reserved
                # for three further frames. East announces in slot 72.
                self.downlink(EAST, request, time, 162 + 4 * sequence, 72, data,
                              active=0 if reply else None, sequence=sequence, mode=mode)
            else:
                self.expect("submit", time, EAST, request, SHIP, mode, data.hex())
                self.expect("result", time + 13 * PS, EAST, request, 3)

    def check(self):
        self.downlink(WEST, 1, 120 * PS, 50, 54, ISSUE, active=1)
        if self.case in ("Earlier", "AutoEarlier"):
            self.downlink(WEST, 2, 385 * PS, 160, 54, CANCEL, active=0)
        else:
            self.downlink(WEST, 2, 386 * PS, 161, 54, CANCEL, missed=True)
        if self.case in ("Recovery", "Replay", "AutoRecovery", "AutoNoFile"):
            automatic = self.case.startswith("Auto")
            received = self.query(automatic)
            if self.case != "AutoNoFile":
                self.downlink(EAST, 1, received, 164 if automatic else 198, 78, CANCEL, active=0)
        if self.case in GRANTS:
            self.congested()
        if self.case == "Replay":
            self.downlink(EAST, 2, 560 * PS, 233, 72, CANCEL)
            self.downlink(EAST, 3, 640 * PS, 266, 72, ISSUE)
        self.expect("finish", 720 * PS, 0, "complete")
        require(not self.transmissions, f"{self.case}: unexpected burst at {list(self.transmissions)}")
        require(not self.arrivals, f"{self.case}: unexpected radio output at {list(self.arrivals)}")
        require(self.observed.keys() == self.expected.keys(), f"{self.case}: missing or unexpected event type")
        for event, expected in self.expected.items():
            # The automatic query can precede the western sender's timeout.
            require(self.observed[event] == sorted(expected), f"{self.case}: wrong {event} sequence")
        print(self.case, "warning changes (ps)", self.observed["active"])


def main():
    Passage("Replay", Path(sys.argv[1]).read_text()).check()
    for case in ("Earlier", "Passage", "Recovery", "AutoRecovery", "AutoEarlier", "AutoNoFile", *GRANTS):
        result = subprocess.run(["ardora", "-u", "Cmdenv", "-n", ".", "-l", "../probe",
                                 "--network=WarningCrossing", "-c", case, "-r", "0", "omnetpp.ini", "_defaults.ini"],
                                capture_output=True, text=True, timeout=120)
        require(result.returncode == 0 and "Simulation time limit reached -- at t=720s" in result.stdout,
                f"{case}: simulation failed\n{result.stderr[-1000:]}\n{result.stdout[-1000:]}")
        Passage(case, result.stdout).check()


if __name__ == "__main__":
    main()
