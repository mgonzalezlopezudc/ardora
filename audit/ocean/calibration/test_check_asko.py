#!/usr/bin/env python3
"""Check that the Askö importer retains only observed and identifiable events."""

import io
import unittest
from collections import Counter

from check_asko import (
    NodeLog,
    Transmission,
    aggregate,
    aggregate_proportion,
    crc8,
    header,
    predict,
    read_log,
    reconstruct,
)


class AskoLogTests(unittest.TestCase):
    def test_baseline_bytes_and_crc(self):
        opinion = (3 << 60) | (66 << 48) | (2 << 42) | (1 << 34) | (42 << 8)
        information = opinion.to_bytes(8, "big")[:-1]
        frame = information + bytes([crc8(information)])
        self.assertEqual(header(frame.hex().encode()), (3, 66, 2, (1 << 26) | 42))
        with self.assertRaisesRegex(ValueError, "CRC"):
            header((frame[:-1] + bytes([frame[-1] ^ 1])).hex().encode())

    def test_transmissions_require_matching_phy_events(self):
        frame = b"33420804010e212b"  # Node 1's first complete frame from the cited archive.
        following = b"3342080406afcba8"
        events = [
            (0, b"composeJanusTxPDU", b"TxJanusFrameNtf frame: [" + frame + b"]"),
            (1, b"composeJanusTxPDU", b"TxJanusFrameNtf frame: [" + following + b"]"),
            (3, b"run", b"TxFrameStartNtf:INFORM[type:#3 txTime:1000 txDuration:550208]"),
            (553, b"run", b"TxFrameNtf:INFORM[type:#3 txTime:850]"),
            (556, b"run", b"TxFrameStartNtf:INFORM[type:#3 txTime:551500 txDuration:550208]"),
            (1109, b"run", b"TxFrameNtf:INFORM[type:#3 txTime:551350]"),
            (1650, b"run", b"TxFrameNtf:INFORM[type:#3 txTime:1102000]"),
        ]
        start = 1_683_550_800_000
        raw = b"".join(str(start + ms).encode() + b"|FINE|org.arl.yoda.Physical/yoda@43:"
                       + method + b"|" + event + b"\n" for ms, method, event in events)
        result = read_log(io.BytesIO(raw), 1)
        self.assertEqual(result.tx, [
            Transmission(1, start + 553, 67178017, 3, 550208),
            Transmission(1, start + 1109, 67547083, 3, 550208),
        ])
        self.assertEqual(result.unresolved_tx_ms, [start + 1650])
        self.assertEqual(result.counts["tx_completion_without_matched_start"], 1)

    def test_identity_matching_keeps_misses_and_abstains_for_repeats(self):
        first, second = (1 << 26) | 23, (1 << 26) | 42
        sent = [
            Transmission(1, 2000, first, 3, 550208),
            Transmission(1, 5000, second, 3, 550208),
            Transmission(1, 5100, second, 3, 550208),
            Transmission(1, 7000, first, 3, 550208),
            Transmission(1, 11_000, first, 3, 550208),
        ]
        logs = {
            1: NodeLog(0, 15_000, "", Counter(), sent, [], []),
            2: NodeLog(0, 11_100, "", Counter(), [], [(2130, first), (5200, second)], []),
        }
        result = reconstruct(logs, 0, 14_000, (-250, 1500)).links["1->2"]
        self.assertEqual(result, Counter(matched_decode=1, ambiguous=2, no_matching_decode=1, outside_receiver_log=1))

    def test_aggregate_retains_boundaries_and_unresolved_transmissions(self):
        adb = (1 << 26) | 23
        sent = [Transmission(1, t, adb, 3, 550208) for t in (10_100, 25_000, 30_000, 39_900)]
        logs = {
            1: NodeLog(0, 50_000, "", Counter(), sent, [], [23_000]),
            2: NodeLog(0, 50_000, "", Counter(), [], [(14_900, adb), (25_300, adb), (40_200, adb)], []),
        }
        counts = aggregate(logs, 10_000, 40_000).links["1->2"]
        rate = aggregate_proportion(counts)
        self.assertEqual(rate["nominal_delivery_fraction"], 0.5)
        self.assertEqual(rate["clock_and_inventory_bounds"], [0.2, 0.75])
        score = predict({"1->2": counts}, {"1->2": 1.0}, 0.5)
        self.assertEqual(score["evaluated"], 4)
        self.assertEqual(score["link_brier"], 0.5)
        self.assertEqual(score["pooled_brier"], 0.25)


if __name__ == "__main__":
    unittest.main()
