#!/usr/bin/env python3
"""Check the Askö raw-log archive and reconstruct a delivery-rate control."""

import argparse
import hashlib
import json
import math
import re
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict, deque
from dataclasses import dataclass, field
from datetime import datetime
from pathlib import Path
from zipfile import ZipFile

ARCHIVE_ROOT = "Askö Field Experiment Data 2023-05/Raw logs"
DEPLOYMENTS = (
    ("first-run", "2023-05-08T13:00:00+00:00", 4, 5),
    ("second-run", "2023-05-09T11:00:00+00:00", 24, 5),
    ("third-run-snr", "2023-05-11T18:30:00+00:00", 16, 6),
    ("final-run-parallel", "2023-05-14T16:30:00+00:00", 16, 6),
)
HOUR_MS = 3_600_000
JOIN_WINDOWS = {"primary": (-250, 1500), "wide": (-500, 2000)}
AGGREGATE_CLOCK_MARGIN_MS = 5000
# JanusHeader.msg and the 176-chip JanusPerRadio profile at 4160 Hz.
ARDORA_VERSION = 4
ARDORA_BASELINE_US = 1_100_000
OPINION = (66, 2)
ADB_MASK = (1 << 34) - 1
LINE = re.compile(rb"^(\d{13})\|[^|]+\|org\.arl\.yoda\.Physical/yoda@\d+:([^|]+)\|([^\r\n]+)")
STAMP = re.compile(rb"^\d{13}\|")
COMPOSE = re.compile(rb"TxJanusFrameNtf frame: \[([0-9a-f]+)\]")
START = re.compile(rb"TxFrameStartNtf:INFORM\[type:#3 txTime:(\d+) txDuration:(\d+)\]")
DONE = re.compile(rb"TxFrameNtf:INFORM\[type:#3 txTime:(\d+)\]")
DECODE = re.compile(rb"RxJanusFrameNtf:INFORM\[type:#3 classUserID:(\d+) appType:(\d+) appData:(\d+) .* rssi:([^ ]+)")


@dataclass(frozen=True)
class Transmission:
    node: int
    end_ms: int
    adb: int
    version: int
    duration_us: int


@dataclass
class NodeLog:
    first_ms: int
    last_ms: int
    sha256: str
    counts: Counter
    tx: list
    rx: list
    unresolved_tx_ms: list


@dataclass
class Delivery:
    counts: Counter = field(default_factory=Counter)
    links: dict = field(default_factory=lambda: defaultdict(Counter))
    by_block: dict = field(default_factory=lambda: defaultdict(Counter))


def crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ (0x07 if crc & 0x80 else 0)) & 0xff
    return crc


def header(hexadecimal):
    raw = bytes.fromhex(hexadecimal.decode("ascii"))
    if len(raw) != 8 or crc8(raw[:7]) != raw[-1]:
        raise ValueError("invalid JANUS baseline frame or CRC")
    bits = int.from_bytes(raw, "big")
    return bits >> 60, (bits >> 48) & 255, (bits >> 42) & 63, (bits >> 8) & ADB_MASK


def read_log(stream, node):
    counts, tx, rx = Counter(), [], []
    unresolved_tx_ms = []
    digest = hashlib.sha256()
    first_ms = last_ms = None
    pending = deque()
    active = None
    for raw in stream:
        digest.update(raw)
        if STAMP.match(raw):
            ms = int(raw[:13])
            first_ms = ms if first_ms is None else min(first_ms, ms)
            last_ms = ms if last_ms is None else max(last_ms, ms)
        row = LINE.match(raw)
        if row is None:
            continue
        ms, method, event = row.groups()
        ms = int(ms)
        if method == b"composeJanusTxPDU" and event.startswith(b"TxJanusFrameNtf frame:"):
            counts["tx_composed"] += 1
            match = COMPOSE.fullmatch(event)
            if match is None:
                raise ValueError("malformed JANUS composition record")
            pending.append((ms, header(match[1])))
        if method != b"run":
            continue
        if event.startswith(b"TxFrameStartNtf:INFORM[type:#3 "):
            match = START.fullmatch(event)
            if match is None:
                raise ValueError("malformed JANUS TX start")
            counts["tx_started"] += 1
            ticks, duration = map(int, match.groups())
            if active is not None:
                counts["tx_started_without_completion"] += 1
                unresolved_tx_ms.append(active[0])
            # The physical agent can compose the next frame before the
            # current frame starts. Starts consume the compose queue in
            # order. A stale record cannot identify a later transmission.
            while pending and ms - pending[0][0] > 2000:
                pending.popleft()
                counts["tx_composed_without_start"] += 1
            frame = pending.popleft()[1] if pending and pending[0][0] <= ms else None
            active = (ms, ticks, duration, frame)
            if frame is None:
                counts["tx_started_without_composed_frame"] += 1
        elif event.startswith(b"TxFrameNtf:INFORM[type:#3 "):
            match = DONE.fullmatch(event)
            if match is None:
                raise ValueError("malformed JANUS TX completion")
            counts["tx_completed"] += 1
            if active is None or abs(active[1] - int(match[1])) > 1000:
                counts["tx_completion_without_matched_start"] += 1
                unresolved_tx_ms.append(ms)
                if active is not None:
                    counts["tx_started_without_completion"] += 1
                    unresolved_tx_ms.append(active[0])
            elif active[3] is None:
                counts["tx_completion_without_composed_frame"] += 1
                unresolved_tx_ms.append(ms)
            else:
                _, _, duration, (version, user, app_type, adb) = active
                counts["tx_valid_baseline_confirmed"] += 1
                counts[f"tx_version_{version}"] += 1
                counts[f"tx_duration_us_{duration}"] += 1
                if version == ARDORA_VERSION and duration == ARDORA_BASELINE_US:
                    counts["tx_matches_ardora_version_and_duration"] += 1
                if (user, app_type) == OPINION:
                    if adb >> 26 != node:
                        counts["tx_opinion_sender_mismatch"] += 1
                        unresolved_tx_ms.append(ms)
                    else:
                        tx.append(Transmission(node, ms, adb, version, duration))
            active = None
        elif event.startswith(b"RxJanusFrameNtf:INFORM[type:#3 "):
            match = DECODE.match(event)
            if match is None:
                raise ValueError("malformed JANUS RX decode")
            user, app_type, adb = (int(match[i]) for i in (1, 2, 3))
            if not 0 <= adb <= ADB_MASK or not math.isfinite(float(match[4].rstrip(b"]"))):
                raise ValueError("invalid baseline decode data or RSSI")
            counts["rx_baseline_decoded_with_rssi"] += 1
            if (user, app_type) == OPINION:
                rx.append((ms, adb))
        elif event.startswith(b"BadFrameNtf:INFORM[type:#3 "):
            counts["rx_bad_frame_notifications"] += 1
        elif event.startswith(b"RxFrameStartNtf:INFORM[type:#3 "):
            counts["rx_detector_start_notifications"] += 1
    counts["tx_composed_without_start"] += len(pending)
    if active is not None:
        counts["tx_started_without_completion"] += 1
        unresolved_tx_ms.append(active[0])
    if first_ms is None:
        raise ValueError("empty modem log")
    if len(set(tx)) != len(tx):
        raise ValueError(f"duplicate confirmed opinion for modem {node}")
    return NodeLog(first_ms, last_ms, digest.hexdigest(), counts,
                   sorted(tx, key=lambda x: x.end_ms), sorted(rx), sorted(unresolved_tx_ms))


def reconstruct(logs, start, stop, join_window):
    minimum, maximum = join_window
    tracks = defaultdict(list)
    for log in logs.values():
        for sent in log.tx:
            tracks[sent.node, sent.adb].append(sent)
    indexed = {key: [sent.end_ms for sent in items] for key, items in tracks.items()}
    result = Delivery()
    for receiver, log in logs.items():
        incoming = defaultdict(list)
        for ms, adb in log.rx:
            key = (adb >> 26, adb)
            times = indexed.get(key, [])
            left = bisect_left(times, ms - maximum)
            right = bisect_right(times, ms - minimum)
            candidates = tracks[key][left:right] if right > left else []
            if start <= ms < stop:
                result.counts["rx_opinion_notifications_in_window"] += 1
                if not candidates:
                    result.counts["rx_with_no_confirmed_sender_candidate"] += 1
            for sent in candidates:
                if sent.node != receiver:
                    incoming[sent].append(len(candidates))
        for sender in logs:
            if sender == receiver:
                continue
            for sent in logs[sender].tx:
                ms = sent.end_ms
                if not start <= ms < stop:
                    continue
                link = f"{sender}->{receiver}"
                block = (ms - start) // (4 * HOUR_MS)
                if ms + minimum < log.first_ms or ms + maximum > log.last_ms:
                    status = "outside_receiver_log"
                else:
                    matches = incoming.pop(sent, [])
                    if not matches:
                        status = "no_matching_decode"
                    elif matches != [1]:
                        status = "ambiguous"
                    else:
                        status = "matched_decode"
                result.links[link][status] += 1
                result.by_block[block, link][status] += 1
                result.counts[status] += 1
    return result


def proportion(counts):
    successes = counts["matched_decode"]
    observed = successes + counts["no_matching_decode"]
    possible = observed + counts["ambiguous"]
    return {
        "delivery_fraction": successes / observed if observed else None,
        "identification_bounds": (
            [successes / possible, (successes + counts["ambiguous"]) / possible] if possible else None
        ),
        **dict(counts),
    }


def count_in_range(times, start, stop):
    return bisect_left(times, stop) - bisect_left(times, start) if stop > start else 0


def aggregate(logs, start, stop):
    """Compare counters by directed link without assigning individual receives."""
    result = Delivery()
    margin = AGGREGATE_CLOCK_MARGIN_MS
    for receiver, received in logs.items():
        from_sender = defaultdict(list)
        for ms, adb in received.rx:
            from_sender[adb >> 26].append(ms)
        for sender, sent in logs.items():
            if sender == receiver:
                continue
            rx_times = from_sender[sender]
            tx_times = [item.end_ms for item in sent.tx]
            link = f"{sender}->{receiver}"
            for block, window_start in enumerate(range(start, stop, 4 * HOUR_MS)):
                begin = max(window_start, sent.first_ms, received.first_ms + margin)
                end = min(window_start + 4 * HOUR_MS, stop, sent.last_ms, received.last_ms - margin)
                if begin >= end:
                    continue
                known = count_in_range(tx_times, begin, end)
                unknown = count_in_range(sent.unresolved_tx_ms, begin, end)
                decoded = count_in_range(rx_times, begin, end)
                rx_min = count_in_range(rx_times, begin + margin, end - margin)
                rx_max = count_in_range(rx_times, begin - margin, end + margin)
                if decoded > known or rx_min > known + unknown:
                    raise ValueError(f"{link} block {block}: a receive counter exceeds the transmission count")
                counts = Counter(matched_decode=decoded, no_matching_decode=known - decoded,
                                 tx_unresolved=unknown, rx_count_min=rx_min, rx_count_max=rx_max)
                result.by_block[block, link].update(counts)
                result.links[link].update(counts)
                result.counts.update(counts)
    return result


def aggregate_proportion(counts):
    known = counts["matched_decode"] + counts["no_matching_decode"]
    possible = known + counts["tx_unresolved"]
    return {
        "known_transmissions": known,
        "decoded_notifications": counts["matched_decode"],
        "nominal_unreceived": counts["no_matching_decode"],
        "nominal_delivery_fraction": counts["matched_decode"] / known if known else None,
        "unresolved_transmissions": counts["tx_unresolved"],
        "clock_and_inventory_bounds": (
            [counts["rx_count_min"] / possible, min(known, counts["rx_count_max"]) / known]
            if known else None
        ),
    }


def predict(result, probabilities, pooled):
    loss_link = loss_pooled = predicted = outcomes = n = 0
    excluded = 0
    for link, counts in result.items():
        successes, misses = counts["matched_decode"], counts["no_matching_decode"]
        if link not in probabilities:
            excluded += successes + misses
            continue
        prob = probabilities[link]
        n += successes + misses
        outcomes += successes
        predicted += (successes + misses) * prob
        loss_link += successes * (1 - prob) ** 2 + misses * prob ** 2
        loss_pooled += successes * (1 - pooled) ** 2 + misses * pooled ** 2
    if not n:
        raise ValueError("no identifiable held-out outcomes on training links")
    return {
        "evaluated": n,
        "resolved_without_training_probability": excluded,
        "delivery_fraction": outcomes / n,
        "link_mean_prediction": predicted / n,
        "link_observed_minus_predicted": (outcomes - predicted) / n,
        "link_brier": loss_link / n,
        "pooled_mean_prediction": pooled,
        "pooled_observed_minus_predicted": outcomes / n - pooled,
        "pooled_brier": loss_pooled / n,
    }


def compare(first, second):
    probabilities = {
        link: proportion(counts)["delivery_fraction"] for link, counts in first.links.items()
        if counts["matched_decode"] + counts["no_matching_decode"]
    }
    pooled = proportion(first.counts)["delivery_fraction"]
    result = predict(second.links, probabilities, pooled)
    result["by_four_hour_block_from_deployment_start"] = {
        i: predict({link: data for (block, link), data in second.by_block.items() if block == i},
                   probabilities, pooled)
        for i in sorted({block for block, _ in second.by_block})
    }
    result["training_link_probabilities"] = probabilities
    return result


def audit(archive_path, training_only=False):
    summaries, results = {}, defaultdict(dict)
    with ZipFile(archive_path) as archive:
        members = archive.namelist()
        for name, date, hours, size in DEPLOYMENTS[:1] if training_only else DEPLOYMENTS:
            start = int(datetime.fromisoformat(date).timestamp() * 1000)
            stop = start + hours * HOUR_MS
            logs = {}
            for node in range(1, size + 1):
                member = f"{ARCHIVE_ROOT}/node-{node}-{name}.txt"
                if members.count(member) != 1:
                    raise ValueError(f"expected exactly one raw log for {name}, modem {node}")
                with archive.open(member) as stream:
                    logs[node] = read_log(stream, node)
            validation = {}
            if name in {"first-run", "second-run"}:
                for window, span in JOIN_WINDOWS.items():
                    delivery = reconstruct(logs, start, stop, span)
                    results[window][name] = delivery
                    validation[window] = {
                        "totals": proportion(delivery.counts),
                        "links": {link: proportion(counts) for link, counts in sorted(delivery.links.items())},
                    }
                delivery = aggregate(logs, start, stop)
                results["aggregate"][name] = delivery
                validation["aggregate"] = {
                    "totals": aggregate_proportion(delivery.counts),
                    "links": {link: aggregate_proportion(counts) for link, counts in sorted(delivery.links.items())},
                }
            summaries[name] = {
                "window_start_utc": date,
                "window_duration_hours": hours,
                "logs": {node: {"sha256": log.sha256, "first_ms_utc": log.first_ms, "last_ms_utc": log.last_ms,
                                "opinion_tx_in_window": sum(start <= sent.end_ms < stop for sent in log.tx),
                                **dict(log.counts)}
                         for node, log in logs.items()},
                "delivery": validation,
            }
    with archive_path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    comparison = {} if training_only else {
        window: compare(items["first-run"], items["second-run"]) for window, items in results.items()
    }
    return {
        "dataset_doi": "10.17632/8sbvv443wk.1",
        "archive_sha256": digest,
        "join_windows_ms": JOIN_WINDOWS,
        "aggregate_clock_margin_ms": AGGREGATE_CLOCK_MARGIN_MS,
        "deployments": summaries,
        "deployment_2_holdout": comparison,
        "ardora_u59": {
            "eligible_paired_attempts": 0,
            "required_packet_version": ARDORA_VERSION,
            "required_baseline_duration_us": ARDORA_BASELINE_US,
            "confirmed_frames_matching_version_and_duration": sum(
                node.get("tx_matches_ardora_version_and_duration", 0)
                for deployment in summaries.values() for node in deployment["logs"].values()
            ),
            "reported_deployments": 4,
            "optimistic_holdout_groups_if_60_40_split": 2,
            "optimistic_three_bin_half_width": math.sqrt(math.log(120) / 4),
            "qualification": "unavailable: frame profile mismatch and no whole-frame mean SNIR for every attempt",
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="published Askö dataset ZIP")
    parser.add_argument("--training-only", action="store_true", help="inspect only deployment 1")
    args = parser.parse_args()
    print(json.dumps(audit(args.archive, args.training_only), indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
