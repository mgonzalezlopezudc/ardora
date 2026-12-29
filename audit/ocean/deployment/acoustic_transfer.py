# SPDX-License-Identifier: LGPL-3.0-or-later
"""Evaluate ASUNA availability in whole-campaign and topology holdouts."""

import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
import hashlib
import io
import json
from math import fsum
from pathlib import Path
import sys
from zipfile import ZipFile

from audit.ocean.deployment import acoustic_forecast as local
from audit.ocean.heldout import asuna

RANGE_EDGES_M = (100, 500, 1000, 2000, 4000)
EARTH_RADIUS_M = 6_371_008.8
TARGET_OFFSET_S = max(asuna.LAGS_SECONDS)
MODELS = ("pooled", "directed_link", "separation", "previous_state", "separation_and_state",
          "repeat_last", "always_down")
PAIR_FIELDS = ("campaign", "topology", "sender", "receiver", "start_s", "stop_s", "lag_s", "range_band", *asuna.COUNTS)
SCORE_FIELDS = ("fold", *PAIR_FIELDS[:7], "pairs", "available_targets", "past_up", "up_after_up",
                "unseen_link_pairs", "unsupported_range_pairs", *[f"{model}_brier" for model in MODELS],
                *[f"{model}_available_brier" for model in MODELS])


@dataclass(frozen=True)
class Counts:
    campaign: str
    topology: int
    sender: int
    receiver: int
    start_s: int
    stop_s: int
    lag_s: int
    range_band: int
    counts: tuple[int, int, int, int]

    @property
    def link(self):
        return self.campaign, self.sender, self.receiver

    @property
    def block(self):
        return self.start_s, self.stop_s

    def row(self):
        return (self.campaign, self.topology, self.sender, self.receiver, *self.block,
                self.lag_s, self.range_band, *self.counts)


def blocks(epochs):
    for start in range(0, epochs, local.BLOCK_SECONDS):
        stop = min(start + local.BLOCK_SECONDS, epochs)
        if stop - start > TARGET_OFFSET_S:
            yield start, stop


def horizontal_ranges_m(campaign, positions):
    """Use explicit coordinate interpretation for each pinned MAT member."""
    import numpy as np

    east, north = positions[..., 0], positions[..., 1]
    asuna.require(np.isfinite(positions).all(), f"nonfinite positions in {campaign}")
    if campaign == "werbellin":
        # The guide labels the series UTM, while the actual values are the
        # longitude and latitude of Werbellin Lake. Reject unit substitution.
        asuna.require(((13 < east) & (east < 14) & (52 < north) & (north < 53)).all(),
                      "Werbellin coordinates no longer agree with geographic source")
        lon, lat = np.radians(east), np.radians(north)
        dlon = lon[:, :, None] - lon[:, None, :]
        dlat = lat[:, :, None] - lat[:, None, :]
        haversine = np.sin(dlat / 2)**2 + np.cos(lat[:, :, None]) * np.cos(lat[:, None, :]) * np.sin(dlon / 2)**2
        return 2 * EARTH_RADIUS_M * np.arcsin(np.sqrt(np.clip(haversine, 0, 1)))
    asuna.require(campaign == "sesimbra" and
                  ((500_000 < east) & (east < 520_000) & (4_200_000 < north) & (north < 4_300_000)).all(),
                  "Sesimbra coordinates no longer agree with projected source")
    return np.hypot(east[:, :, None] - east[:, None, :], north[:, :, None] - north[:, None, :])


def count_pairs(campaign, topology, top, adj, tech, ranges_m):
    import numpy as np

    capable = tech[0, :, 0].astype(bool)
    selected = capable[:, None] & capable[None, :] & adj[0].astype(bool)
    np.fill_diagonal(selected, False)
    links = np.argwhere(selected)
    asuna.require(len(links) == local.LINK_COUNTS[campaign][topology - 1], "unexpected topology link count")
    bands = np.searchsorted(RANGE_EDGES_M, ranges_m, side="right")
    band_count = len(RANGE_EDGES_M) + 1
    for sender, receiver in links:
        flags = top[:, sender, receiver, 0].astype(int)
        link_bands = bands[:, sender, receiver]
        for start, stop in blocks(len(flags)):
            targets = np.arange(start + TARGET_OFFSET_S, stop)
            for lag in asuna.LAGS_SECONDS:
                issues = targets - lag
                codes = 4 * link_bands[issues] + 2 * flags[issues] + flags[targets]
                by_band = np.bincount(codes, minlength=4 * band_count).reshape(band_count, 4)
                for band, counts in enumerate(by_band):
                    if counts.any():
                        yield Counts(campaign, topology, int(sender) + 1, int(receiver) + 1,
                                     start, stop, lag, band, tuple(map(int, counts)))


def extract(path):
    import numpy as np
    from scipy.io import loadmat

    with path.open("rb") as stream:
        asuna.require(hashlib.file_digest(stream, "sha256").hexdigest() == asuna.ARCHIVE_SHA256,
                      "ASUNA archive differs from the pinned download")
    with ZipFile(path) as archive:
        for campaign, (member, digest, nodes, technologies, lengths) in asuna.CAMPAIGNS.items():
            source = archive.read("shared_measurements/" + member)
            asuna.require(hashlib.sha256(source).hexdigest() == digest, f"unexpected {campaign} MAT file")
            data = loadmat(io.BytesIO(source))
            coordinates = [data[f"LocMat{topology}"] for topology in range(1, len(lengths) + 1)]
            asuna.require(np.array_equal(np.concatenate(coordinates), data["FullLocMat"]),
                          f"{campaign} position segments differ from the combined array")
            for topology, (epochs, positions) in enumerate(zip(lengths, coordinates), 1):
                asuna.require(positions.shape == (epochs, nodes, 3), f"invalid coordinate dimensions in {campaign}")
                matrices = asuna.matrices(data, str(topology), epochs, nodes, technologies)
                yield from count_pairs(campaign, topology, *matrices, horizontal_ranges_m(campaign, positions))


def read_pairs(path):
    designs = {(campaign, topology): (nodes, epochs, local.LINK_COUNTS[campaign][topology - 1])
               for campaign, (_, _, nodes, _, lengths) in asuna.CAMPAIGNS.items()
               for topology, epochs in enumerate(lengths, 1)}
    links = defaultdict(lambda: defaultdict(set))
    totals = defaultdict(list)
    records, seen = [], set()
    with path.open(newline="") as stream:
        reader = csv.reader(stream)
        asuna.require(tuple(next(reader, ())) == PAIR_FIELDS, "incorrect transfer inventory columns")
        for campaign, *values in reader:
            topology, sender, receiver, start, stop, lag, band, *counts = map(int, values)
            key = campaign, topology
            asuna.require(key in designs, f"unknown topology: {key}")
            nodes, _, _ = designs[key]
            asuna.require(sender != receiver and all(1 <= node <= nodes for node in (sender, receiver)),
                          f"invalid directed link: {key} {sender}->{receiver}")
            identity = campaign, topology, sender, receiver, start, stop, lag, band
            asuna.require(identity not in seen and 0 <= band <= len(RANGE_EDGES_M) and len(counts) == 4 and
                          min(counts) >= 0 and sum(counts) > 0, f"invalid or duplicate pair counts: {identity}")
            records.append(Counts(*identity, tuple(counts)))
            seen.add(identity)
            links[key][sender, receiver].add((start, stop, lag))
            totals[identity[:6], lag].append(tuple(counts))
    for key, (_, epochs, link_count) in designs.items():
        expected = {(start, stop, lag) for start, stop in blocks(epochs) for lag in asuna.LAGS_SECONDS}
        actual = links[key]
        asuna.require(len(actual) == link_count and all(intervals == expected for intervals in actual.values()),
                      f"incomplete blocked inventory in {key}")
    per_target = defaultdict(set)
    for (identity, _), cells in totals.items():
        counts = asuna.combine(cells)
        start, stop = identity[-2:]
        asuna.require(sum(counts) == stop - start - TARGET_OFFSET_S, f"invalid pair denominator: {identity}")
        per_target[identity].add(counts[1] + counts[3])
    asuna.require(all(len(positive_counts) == 1 for positive_counts in per_target.values()),
                  "forecast ages differ in available target counts")
    return records


def probability(counts, prior=0.0, weight=0):
    return (counts[1] + counts[3] + weight * prior) / (sum(counts) + weight)


def by_previous_state(counts, prior):
    down_down, down_up, up_down, up_up = counts
    return tuple((success + local.PRIOR_WEIGHT * mean) / (total + local.PRIOR_WEIGHT)
                 for success, total, mean in ((down_up, down_down + down_up, prior[0]),
                                               (up_up, up_down + up_up, prior[1])))


@dataclass(frozen=True)
class Fit:
    pooled: float
    link: dict
    separation: dict
    previous_state: tuple[float, float]
    separation_and_state: dict

    def predictions(self, record):
        link = self.link.get(record.link, self.pooled)
        separation = self.separation.get(record.range_band, self.pooled)
        return dict(zip(MODELS, ((self.pooled, self.pooled), (link, link), (separation, separation),
                                 self.previous_state, self.separation_and_state.get(record.range_band, self.previous_state),
                                 (0.0, 1.0), (0.0, 0.0))))


def fit_forecasts(donor):
    by_link, by_band = defaultdict(list), defaultdict(list)
    for record in donor:
        by_link[record.link].append(record.counts)
        by_band[record.range_band].append(record.counts)
    all_counts = asuna.combine(record.counts for record in donor)
    pooled = probability(all_counts)
    state = by_previous_state(all_counts, (pooled, pooled))
    by_band = {band: asuna.combine(counts) for band, counts in by_band.items()}
    return Fit(pooled,
               {link: probability(asuna.combine(counts), pooled, local.PRIOR_WEIGHT) for link, counts in by_link.items()},
               {band: probability(counts, pooled, local.PRIOR_WEIGHT) for band, counts in by_band.items()},
               state, {band: by_previous_state(counts, state) for band, counts in by_band.items()})


def partitions(records):
    campaigns = sorted({record.campaign for record in records})
    for campaign in campaigns:
        donor = [record for record in records if record.campaign != campaign]
        holdout = [record for record in records if record.campaign == campaign]
        yield f"campaign/{campaign}", donor, holdout
    for campaign in campaigns:
        same_campaign = [record for record in records if record.campaign == campaign]
        for topology in sorted({record.topology for record in same_campaign}):
            donor = [record for record in same_campaign if record.topology != topology]
            holdout = [record for record in same_campaign if record.topology == topology]
            yield f"topology/{campaign}/{topology}", donor, holdout


def score(rows, forecast):
    counts = asuna.combine(record.counts for record in rows)
    total = sum(counts)
    available = counts[1] + counts[3]
    all_losses, available_losses, probability_sums = defaultdict(list), defaultdict(list), defaultdict(list)
    unseen, unsupported = 0, 0
    for record in rows:
        down_down, down_up, up_down, up_up = record.counts
        pairs = sum(record.counts)
        unseen += pairs if record.link not in forecast.link else 0
        unsupported += pairs if record.range_band not in forecast.separation else 0
        for model, (down, up) in forecast.predictions(record).items():
            all_losses[model].append(local.squared_error(record.counts, (down, up)))
            available_losses[model].append(local.squared_error((0, down_up, 0, up_up), (down, up)))
            probability_sums[model].append(down * (down_down + down_up) + up * (up_down + up_up))
    return {"pairs": total, "available_targets": available, "past_up": counts[2] + counts[3],
            "up_after_up": counts[3], "unseen_link_pairs": unseen, "unsupported_range_pairs": unsupported,
            "brier": {model: fsum(all_losses[model]) / total for model in MODELS},
            "available_brier": {model: fsum(available_losses[model]) / available if available else None for model in MODELS},
            "mean_prediction": {model: fsum(probability_sums[model]) / total for model in MODELS}}


def evaluate(records, *, include_blocks=False):
    results, details = {}, []
    for label, donor, holdout in partitions(records):
        results[label] = {"donor_topologies": sorted({(row.campaign, row.topology) for row in donor}), "ages": {}}
        for lag in asuna.LAGS_SECONDS:
            training = [record for record in donor if record.lag_s == lag]
            testing = [record for record in holdout if record.lag_s == lag]
            forecast = fit_forecasts(training)
            results[label]["ages"][lag] = {
                "donor": {"pairs": sum(sum(row.counts) for row in training), "pooled": forecast.pooled,
                          "previous_state": forecast.previous_state, "ranges": forecast.separation},
                "holdout": score(testing, forecast),
            }
            if include_blocks:
                groups = defaultdict(list)
                for record in testing:
                    groups[record.row()[:7]].append(record)
                for key, group in sorted(groups.items()):
                    entry = score(group, forecast)
                    details.append((label, *key, entry["pairs"], entry["available_targets"], entry["past_up"],
                                    entry["up_after_up"], entry["unseen_link_pairs"], entry["unsupported_range_pairs"],
                                    *entry["brier"].values(), *entry["available_brier"].values()))
    summary = {"archive_sha256": asuna.ARCHIVE_SHA256, "block_s": local.BLOCK_SECONDS,
               "target_offset_s": TARGET_OFFSET_S, "primary_lag_s": local.PRIMARY_LAG_SECONDS,
               "prior_weight": local.PRIOR_WEIGHT, "range_edges_m": RANGE_EDGES_M, "folds": results}
    return summary, details


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("extract", help="read the original ASUNA ZIP with NumPy and SciPy").add_argument("archive", type=Path)
    commands.add_parser("score", help="score aggregate pair counts").add_argument("pairs", type=Path)
    commands.add_parser("blocks", help="write directed-link and block scores").add_argument("pairs", type=Path)
    args = parser.parse_args()
    if args.command == "extract":
        records = list(extract(args.archive))
        writer = csv.writer(sys.stdout, lineterminator="\n")
        writer.writerow(PAIR_FIELDS)
        writer.writerows(record.row() for record in records)
    else:
        summary, details = evaluate(read_pairs(args.pairs), include_blocks=args.command == "blocks")
        if args.command == "blocks":
            writer = csv.writer(sys.stdout, lineterminator="\n")
            writer.writerow(SCORE_FIELDS)
            writer.writerows(details)
        else:
            print(json.dumps(summary, indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
