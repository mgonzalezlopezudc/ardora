# SPDX-License-Identifier: LGPL-3.0-or-later
"""Score chronological acoustic link forecasts against ASUNA availability records."""

import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
import hashlib
import io
import json
from math import sqrt
from pathlib import Path
from sys import stdout
from zipfile import ZipFile

from audit.ocean.heldout import asuna

GAP_SECONDS = 60
BLOCK_SECONDS = 180
PRIOR_WEIGHT = 20
PRIMARY_LAG_SECONDS = 30
MODELS = ("pooled_constant", "link_constant", "link_state", "repeat_last", "always_down")
SUPPORTS = ("within_block", "same_targets")
FIELDS = ("campaign", "topology", "sender", "receiver", "split", "start_s", "stop_s", "lag_s", "support", *asuna.COUNTS)
LINK_COUNTS = {"werbellin": (9, 9, 10, 8, 10), "sesimbra": (9, 9, 9)}


@dataclass(frozen=True)
class PairCounts:
    campaign: str
    topology: int
    sender: int
    receiver: int
    split: str
    start_s: int
    stop_s: int
    lag_s: int
    support: str
    counts: tuple[int, int, int, int]

    @property
    def link(self):
        return self.sender, self.receiver

    @property
    def block(self):
        return self.start_s, self.stop_s

    def row(self):
        return (self.campaign, self.topology, self.sender, self.receiver, self.split,
                self.start_s, self.stop_s, self.lag_s, self.support, *self.counts)


def intervals(epochs):
    fit_end = epochs // 2
    yield "fit", 0, fit_end
    for start in range(fit_end + GAP_SECONDS, epochs, BLOCK_SECONDS):
        yield "test", start, min(start + BLOCK_SECONDS, epochs)


def target_offset(lag, support):
    return max(asuna.LAGS_SECONDS) if support == "same_targets" else lag


def count_pairs(campaign, topology, top, adj, tech):
    import numpy as np

    capable = tech[0, :, 0].astype(bool)
    selected = capable[:, None] & capable[None, :] & adj[0].astype(bool)
    np.fill_diagonal(selected, False)
    links = np.argwhere(selected)
    asuna.require(len(links) == LINK_COUNTS[campaign][topology - 1], "unexpected topology link count")
    for sender, receiver in links:
        availability = top[:, sender, receiver, 0].astype(int)
        for split, start, stop in intervals(len(availability)):
            flags = availability[start:stop]
            for lag in asuna.LAGS_SECONDS:
                for support in SUPPORTS:
                    offset = target_offset(lag, support)
                    if len(flags) <= offset:
                        continue
                    codes = 2 * flags[offset - lag:-lag] + flags[offset:]
                    counts = tuple(map(int, np.bincount(codes, minlength=4)))
                    yield PairCounts(campaign, topology, int(sender) + 1, int(receiver) + 1,
                                     split, start, stop, lag, support, counts)


def extract(path):
    from scipy.io import loadmat

    with path.open("rb") as stream:
        asuna.require(hashlib.file_digest(stream, "sha256").hexdigest() == asuna.ARCHIVE_SHA256,
                      "ASUNA archive differs from the pinned download")
    with ZipFile(path) as archive:
        for campaign, (member, digest, nodes, technologies, lengths) in asuna.CAMPAIGNS.items():
            source = archive.read("shared_measurements/" + member)
            asuna.require(hashlib.sha256(source).hexdigest() == digest, f"unexpected {campaign} MAT file")
            data = loadmat(io.BytesIO(source))
            for topology, epochs in enumerate(lengths, 1):
                matrices = asuna.matrices(data, str(topology), epochs, nodes, technologies)
                yield from count_pairs(campaign, topology, *matrices)


def read_pairs(path):
    designs = {(campaign, topology): (nodes, epochs, LINK_COUNTS[campaign][topology - 1])
               for campaign, (_, _, nodes, _, lengths) in asuna.CAMPAIGNS.items()
               for topology, epochs in enumerate(lengths, 1)}
    inventory = defaultdict(set)
    with path.open(newline="") as stream:
        reader = csv.reader(stream)
        asuna.require(tuple(next(reader, ())) == FIELDS, "incorrect pair inventory columns")
        records = []
        for raw in reader:
            campaign, topology, sender, receiver, split, start, stop, lag, support, *cells = raw
            record = PairCounts(campaign, int(topology), int(sender), int(receiver), split, int(start),
                                int(stop), int(lag), support, tuple(map(int, cells)))
            key = record.campaign, record.topology
            asuna.require(key in designs, f"unknown topology: {key}")
            nodes, _, _ = designs[key]
            asuna.require(record.sender != record.receiver and all(1 <= node <= nodes for node in record.link),
                          f"invalid directed link: {key} {record.link}")
            pair = record.split, record.start_s, record.stop_s, record.lag_s, record.support
            expected_count = record.stop_s - record.start_s - target_offset(record.lag_s, record.support)
            link_inventory = inventory[key, record.link]
            asuna.require(pair not in link_inventory and len(record.counts) == 4 and
                          min(record.counts) >= 0 and sum(record.counts) == expected_count,
                          f"invalid counts or duplicate interval: {key} {record.link} {pair}")
            link_inventory.add(pair)
            records.append(record)
    for key, (_, epochs, links) in designs.items():
        expected = {(split, start, stop, lag, support) for split, start, stop in intervals(epochs)
                    for lag in asuna.LAGS_SECONDS for support in SUPPORTS
                    if stop - start > target_offset(lag, support)}
        actual = [pairs for (topology, _), pairs in inventory.items() if topology == key]
        asuna.require(len(actual) == links and all(pairs == expected for pairs in actual),
                      f"incomplete or invalid intervals: {key}")
    return records


def fit_forecasts(fit):
    counts = asuna.combine(record.counts for record in fit)
    pooled = (counts[1] + counts[3]) / sum(counts)
    forecasts = {}
    for record in fit:
        down_down, down_up, up_down, up_up = record.counts
        link = (down_up + up_up + PRIOR_WEIGHT * pooled) / (sum(record.counts) + PRIOR_WEIGHT)
        down = (down_up + PRIOR_WEIGHT * link) / (down_down + down_up + PRIOR_WEIGHT)
        up = (up_up + PRIOR_WEIGHT * link) / (up_down + up_up + PRIOR_WEIGHT)
        forecasts[record.link] = dict(zip(MODELS, ((pooled, pooled), (link, link), (down, up), (0, 1), (0, 0))))
    return forecasts


def squared_error(counts, forecast):
    down_down, down_up, up_down, up_up = counts
    down, up = forecast
    return down_down * down**2 + down_up * (1 - down)**2 + up_down * up**2 + up_up * (1 - up)**2


def centered_moments(counts):
    down_down, down_up, up_down, up_up = counts
    total = sum(counts)
    past_up = up_down + up_up
    future_up = down_up + up_up
    return (up_up - past_up * future_up / total,
            past_up * (total - past_up) / total,
            future_up * (total - future_up) / total)


def correlation(moments):
    cross, past, future = moments
    return cross / sqrt(past * future) if past > 0 and future > 0 else None


def summarize(scored):
    total_counts = asuna.combine(record.counts for record, _ in scored)
    down_down, down_up, up_down, up_up = total_counts
    total = sum(total_counts)
    by_link = defaultdict(list)
    for record, _ in scored:
        by_link[record.campaign, record.topology, record.link].append(record.counts)
    contributions = [centered_moments(record.counts) for record, _ in scored]
    link_moments = [centered_moments(asuna.combine(counts)) for counts in by_link.values()]
    return {
        "pairs": total,
        "available_targets": down_up + up_up,
        "past_up": up_down + up_up,
        "up_after_up": up_up,
        "down_after_down": down_down,
        "past_down": down_down + down_up,
        "pooled_correlation": correlation(centered_moments(total_counts)),
        "within_link_correlation": correlation(asuna.combine(link_moments)),
        "within_link_block_correlation": correlation(asuna.combine(contributions)),
        "link_blocks_with_variation_in_both_flags": sum(past > 0 and future > 0 for _, past, future in contributions),
        "link_blocks": len(contributions),
        "brier": {model: sum(loss[model] for _, loss in scored) / total for model in MODELS},
    }


def evaluate_support(records, support):
    segments = defaultdict(list)
    for record in records:
        if record.support == support:
            segments[record.campaign, record.topology, record.lag_s].append(record)
    campaigns = defaultdict(list)
    topology_results = {}
    for (campaign, topology, lag), rows in sorted(segments.items()):
        fit = fit_forecasts([record for record in rows if record.split == "fit"])
        scored = [(record, {model: squared_error(record.counts, forecast)
                            for model, forecast in fit[record.link].items()})
                  for record in rows if record.split == "test"]
        campaigns[campaign, lag].extend(scored)
        if support == "within_block":
            blocks = defaultdict(list)
            for record, losses in scored:
                blocks[record.block].append((record, losses))
            topology_results.setdefault(campaign, {}).setdefault(topology, {})[lag] = {
                **summarize(scored),
                "blocks": [{"start_s": start, "stop_s": stop, **summarize(block)}
                           for (start, stop), block in sorted(blocks.items())],
            }
    campaign_results = {}
    for (campaign, lag), scored in sorted(campaigns.items()):
        campaign_results.setdefault(campaign, {})[lag] = summarize(scored)
    return campaign_results, topology_results


def evaluate(records):
    campaigns, topologies = evaluate_support(records, "within_block")
    same_targets, _ = evaluate_support(records, "same_targets")
    return {"archive_sha256": asuna.ARCHIVE_SHA256, "primary_lag_s": PRIMARY_LAG_SECONDS,
            "gap_s": GAP_SECONDS, "test_block_s": BLOCK_SECONDS, "prior_weight": PRIOR_WEIGHT,
            "campaigns": campaigns, "topologies": topologies, "same_target_sensitivity": same_targets}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    extraction = commands.add_parser("extract", help="read the original ASUNA ZIP with NumPy and SciPy")
    extraction.add_argument("archive", type=Path)
    scoring = commands.add_parser("score", help="score aggregate pair counts without external dependencies")
    scoring.add_argument("pairs", type=Path)
    args = parser.parse_args()
    if args.command == "extract":
        records = list(extract(args.archive))
        writer = csv.writer(stdout, lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(record.row() for record in records)
    else:
        print(json.dumps(evaluate(read_pairs(args.pairs)), indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
