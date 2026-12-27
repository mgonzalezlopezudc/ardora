"""Reconstruct Observatory VI campaign outcomes from shore receipt logs."""

import math
from pathlib import Path
import statistics


SLOTS_PER_DAY = 72
SECTOR_COUNT = 32
SITES_PER_SECTOR = 64
SITE_COUNT = SECTOR_COUNT * SITES_PER_SECTOR
DEPLOYMENT_DAYS = 365
MAX_RECEIPT_AGE = 9
LOOK_CRITICAL_VALUES = {
    8: 3.6358074219539622,
    16: 3.0362832228211647,
    32: 2.818308157362026,
}


def _integer_rows(path):
    with path.open("rb") as stream:
        for line_number, line in enumerate(stream, 1):
            try:
                first, second, third = line.split(b",")
                third = third.rstrip(b"\r\n")
                if not (first.isdigit() and second.isdigit() and third.isdigit()):
                    raise ValueError("non-decimal field")
                first, second, third = int(first), int(second), int(third)
            except ValueError as error:
                raise ValueError(f"{path}:{line_number}: expected three integers") from error
            yield line_number, first, second, third


def _events(path, days):
    event_days = set()
    patches = {}
    for line, day, onset, sector in _integer_rows(path):
        if not (0 <= day < days and onset // SLOTS_PER_DAY == day and 0 <= sector < SECTOR_COUNT):
            raise ValueError(f"{path}:{line}: event outside its day or sector bounds")
        if day in event_days:
            raise ValueError(f"{path}:{line}: repeated event day {day}")
        event_days.add(day)
        for phase in range(3):
            patches.setdefault((sector, onset + phase), []).append((day, onset, phase))
    if len(event_days) != days:
        raise ValueError(f"{path}: expected one event per day, found {len(event_days)} of {days}")
    return patches


def _receipts(path, horizon):
    previous_arrival = -1
    newest_acquisition = [-1] * SITE_COUNT
    seen = [0] * SITE_COUNT
    recent_mask = (1 << MAX_RECEIPT_AGE) - 1
    for line, arrival, site, acquisition in _integer_rows(path):
        if not (previous_arrival <= arrival < horizon and 0 <= site < SITE_COUNT
                and 0 <= acquisition <= arrival and arrival - acquisition < MAX_RECEIPT_AGE):
            raise ValueError(f"{path}:{line}: receipt outside ordering, time, age or site bounds")
        previous_arrival = arrival

        # Older acquisitions more than eight ticks behind the newest cannot arrive again.
        offset = newest_acquisition[site] - acquisition
        if offset < 0:
            seen[site] = (seen[site] << -offset) & recent_mask if offset > -MAX_RECEIPT_AGE else 0
            newest_acquisition[site] = acquisition
            offset = 0
        flag = 1 << offset
        if seen[site] & flag:
            raise ValueError(f"{path}:{line}: repeated shore receipt for site {site} at {acquisition}")
        seen[site] |= flag
        yield arrival, site, acquisition


def _adjacent_sites(site):
    sector_start = (site // SITES_PER_SECTOR) * SITES_PER_SECTOR
    y, x = divmod(site % SITES_PER_SECTOR, 8)
    return tuple(
        sector_start + row * 8 + column
        for row in range(max(0, y - 1), min(8, y + 2))
        for column in range(max(0, x - 1), min(8, x + 2))
        if (row, column) != (y, x)
    )


NEIGHBORS = tuple(map(_adjacent_sites, range(SITE_COUNT)))


def _match(patches, hits, sector, site, acquisition, slot_end):
    y, x = divmod(site % SITES_PER_SECTOR, 8)
    if 2 <= y <= 5:
        for day, onset, phase in patches.get((sector, acquisition), ()):
            if 1 + phase <= x <= 4 + phase and onset < slot_end <= onset + 12:
                hits.add(day)


def _warnings(receipts, patches, horizon):
    newest_high = [-3] * SITE_COUNT
    last_warning = [-6] * SECTOR_COUNT
    hits = set()
    alerts = 0
    for arrival, site, acquisition in receipts:
        if acquisition < newest_high[site]:
            continue
        newest_high[site] = acquisition
        slot_end = arrival + 1
        sector = site // SITES_PER_SECTOR
        if (slot_end >= horizon or slot_end - acquisition > 2
                or slot_end - last_warning[sector] < 6):
            continue
        for neighbor in NEIGHBORS[site]:
            if slot_end - newest_high[neighbor] <= 2:
                last_warning[sector] = slot_end
                alerts += 1
                _match(patches, hits, sector, site, acquisition, slot_end)
                _match(patches, hits, sector, neighbor, newest_high[neighbor], slot_end)
                break
    return {"hits": len(hits), "alerts": alerts}


def _fresh_site_slots(receipts, horizon):
    fresh_through = [0] * SITE_COUNT
    fresh = 0
    for arrival, site, acquisition in receipts:
        # Count only the slot ends this receipt adds beyond previous coverage.
        expires = min(horizon, acquisition + 12)
        first_uncovered = max(arrival, fresh_through[site]) + 1
        if expires >= first_uncovered:
            fresh += expires - first_uncovered + 1
            fresh_through[site] = expires
    return fresh


def rescore(folder: Path, days: int, reference: bool):
    """Return warning counts and, for the reference run, fresh site-slots."""
    if type(days) is not int or days < 1:
        raise ValueError("days must be a positive integer")
    horizon = days * SLOTS_PER_DAY
    patches = _events(folder / "events.csv", days)
    result = _warnings(_receipts(folder / "high.csv", horizon), patches, horizon)
    if reference:
        result["fresh"] = _fresh_site_slots(_receipts(folder / "receipts.csv", horizon), horizon)
    return result


def inference(rows):
    """Return paired Student intervals for P1 − P0 and P2 − P1."""
    policies = {0: 0, 1: 1, 2: 2, "P0": 0, "P1": 1, "P2": 2}
    counts = {}
    for row in rows:
        seed, policy, hits = row["seed"], row["policy"], row["hits"]
        if (type(seed) is not int or type(policy) not in (int, str) or policy not in policies
                or type(hits) is not int or not 0 <= hits <= DEPLOYMENT_DAYS):
            raise ValueError(f"invalid campaign row {row}")
        key = seed, policies[policy]
        if key in counts:
            raise ValueError(f"duplicate seed and policy {key}")
        counts[key] = hits
    count, remainder = divmod(len(counts), 3)
    if remainder or count not in LOOK_CRITICAL_VALUES:
        raise ValueError("expected 8, 16 or 32 complete deployment blocks")
    seeds = range(900, 900 + count)
    if counts.keys() != {(seed, policy) for seed in seeds for policy in range(3)}:
        raise ValueError("expected each policy for every consecutive seed starting at 900")
    scale = LOOK_CRITICAL_VALUES[count] / (DEPLOYMENT_DAYS * math.sqrt(count))
    intervals = []
    for policy in (1, 2):
        differences = [counts[seed, policy] - counts[seed, policy - 1] for seed in seeds]
        intervals.append({"mean": statistics.mean(differences) / DEPLOYMENT_DAYS,
                          "half": scale * statistics.stdev(differences)})
    return intervals


def should_stop(intervals):
    """Return whether both contrasts meet the precision criterion with observed variance."""
    return len(intervals) == 2 and all(0 < interval["half"] <= 0.02 for interval in intervals)
