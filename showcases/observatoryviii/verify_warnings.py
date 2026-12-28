# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independently replay and score adaptive warnings for Observatory VIII's normal field."""

import csv
from itertools import zip_longest
from pathlib import Path
import re


POINTS = ("local", "gateway", "shore")
MODES = ("clear", "blackout", "satellite", "relay", "rescue")
EVENT_COLUMNS = ("day", "slot", "sector")
HIGH_COLUMNS = ("endpoint", "minute", "site", "tick", "route", "traffic")
ALARM_COLUMNS = (
    "seed", "field", "mode", "point", "rule", "minute", "sector", "reason",
    "members", "triggerRoute", "result", "event",
)


def _rows(path, columns):
    with path.open(newline="") as stream:
        reader = csv.reader(stream, strict=True)
        if next(reader, None) != list(columns):
            raise ValueError(f"{path}: expected columns {columns}")
        for line, row in enumerate(reader, 2):
            if len(row) != len(columns):
                raise ValueError(f"{path}:{line}: expected {len(columns)} fields")
            yield row


def _neighbors(local):
    y, x = divmod(local, 8)
    return tuple(
        8 * peer_y + peer_x
        for peer_y in range(max(0, y - 1), min(7, y + 1) + 1)
        for peer_x in range(max(0, x - 1), min(7, x + 1) + 1)
        if (peer_y, peer_x) != (y, x)
    )


NEIGHBORS = tuple(map(_neighbors, range(64)))


def _replay(path, horizon):
    latest = {point: {} for point in POINTS}
    last_warning = {point: {} for point in POINTS}
    last_minute = dict.fromkeys(POINTS, -1)
    for line, row in enumerate(_rows(path, HIGH_COLUMNS), 2):
        point, minute, site, tick, route, traffic = row
        minute, site, tick, route, traffic = map(int, (minute, site, tick, route, traffic))
        if (point not in POINTS or not 0 <= site < 2048 or
                not 0 <= tick * 20 < minute < horizon or
                minute < last_minute[point] or route not in (1, 2, 3, 4) or
                traffic not in (0, 1, 2)):
            raise ValueError(f"{path}:{line}: invalid high observation")
        # Preserve receipt order within a minute at each endpoint.
        last_minute[point] = minute
        history = latest[point]
        previous, _ = history.get(site, (-1, -1))
        if tick <= previous:
            continue
        history[site] = tick, previous

        sector, local = divmod(site, 64)
        oldest_sample_minute = minute - 40
        if tick * 20 < oldest_sample_minute or minute - last_warning[point].get(sector, -120) < 120:
            continue
        peers = []
        for neighbor in NEIGHBORS[local]:
            peer = sector * 64 + neighbor
            peer_tick, _ = history.get(peer, (-1, -1))
            if peer_tick >= 0 and peer_tick * 20 >= oldest_sample_minute:
                peers.append((peer, peer_tick))
        if len(peers) >= 2:
            selected = peers[:2]
            reason = "triple"
        elif (len(peers) == 1 and previous == tick - 1 and
              previous >= 0 and previous * 20 >= oldest_sample_minute):
            peer, _ = peers[0]
            if history[peer] != (tick, previous):
                continue
            selected = peers
            reason = "persistent"
        else:
            continue
        last_warning[point][sector] = minute
        yield point, minute, sector, reason, [(site, tick), *selected], route


def _score(event_by_day, hits, minute, sector, members):
    for site, tick in members:
        index, onset, event_sector = event_by_day[tick // 72]
        lag = minute - onset * 20
        phase = tick - onset
        y, x = divmod(site % 64, 8)
        # The 4 × 4 patch moves one column east in each of its three slots.
        if (event_sector == sector and 0 < lag <= 240 and 0 <= phase < 3 and
                2 <= y <= 5 and 1 + phase <= x <= 4 + phase):
            if index in hits:
                return "repeat", str(index)
            hits[index] = lag
            return "hit", str(index)
    return "outside", ""


def verify(folder, days):
    """Return each endpoint's event-index-to-lag map and unmatched warning count.

    The folder must describe a complete normal-field run. Raise ValueError
    for a warning log that differs from the independent replay.
    """
    folder = Path(folder)
    if not 1 <= days <= 365:
        raise ValueError("days must be between 1 and 365")
    case = re.fullmatch(r"(\d+)-([a-z]+)-([a-z]+)", folder.name)
    identity = case.groups() if case else None
    if identity and identity[1] != "normal":
        raise ValueError(f"{folder}: only the normal field is supported")

    event_by_day = {}
    for index, row in enumerate(_rows(folder / "events.csv", EVENT_COLUMNS)):
        day, onset, sector = map(int, row)
        if not (day == index < days and 6 <= onset - 72 * day <= 59 and 0 <= sector < 32):
            raise ValueError(f"{folder}/events.csv: invalid event at index {index}")
        event_by_day[day] = index, onset, sector
    if len(event_by_day) != days:
        raise ValueError(f"{folder}/events.csv: expected one event per day")

    hits = {point: {} for point in POINTS}
    unmatched = dict.fromkeys(POINTS, 0)
    alarms = {point: [] for point in POINTS}
    for point, minute, sector, reason, members, route in _replay(folder / "high.csv", days * 1440):
        outcome, event = _score(event_by_day, hits[point], minute, sector, members)
        unmatched[point] += outcome != "hit"
        witnesses = " ".join(f"{site}@{tick}" for site, tick in members)
        alarms[point].append([point, "adaptive", str(minute), str(sector), reason,
                              witnesses, str(route), outcome, event])

    path = folder / "alarms.csv"
    # The producer omits the file for a run with zero warnings.
    actual_rows = _rows(path, ALARM_COLUMNS) if path.exists() else ()
    predicted_rows = (row for point in POINTS for row in alarms[point])
    for line, (actual, predicted) in enumerate(zip_longest(actual_rows, predicted_rows), 2):
        if actual is None or predicted is None or actual[3:] != predicted:
            raise ValueError(f"{path}:{line}: expected {predicted}, got {actual}")
        seed, field, mode = actual[:3]
        if identity is None:
            identity = seed, field, mode
        if (not seed.isdecimal() or int(seed) < 1 or field != "normal" or
                mode not in MODES or tuple(actual[:3]) != identity):
            raise ValueError(f"{path}:{line}: inconsistent case identity {actual[:3]}")

    return {point: (hits[point], unmatched[point]) for point in POINTS}
