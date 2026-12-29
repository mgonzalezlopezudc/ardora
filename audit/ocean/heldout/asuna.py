#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Extract ASUNA availability pairs and score cross-campaign predictions."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
from zipfile import ZipFile

LAGS_SECONDS = (1, 5, 30, 60)
ARCHIVE_SHA256 = "c29e05c4b55dfd179f482c41a875b31542e6596b3e45d74ea4e0decc032fe928"
# One-second epochs. The first technology axis is LF (18–34 kHz) in Werbellin.
CAMPAIGNS = {
    "werbellin": ("Berlin_Multimodal/BerlinMultimodal-06-16.mat",
                  "b4718b18d286338c2906c809f16dd98294f6cae540567a3924f5c306b7a3f26a",
                  6, 3, (600, 600, 600, 600, 600)),
    "sesimbra": ("REP/REP-07-16.mat",
                 "6e18a2fa405f45ebd570d6db1a9a422474799b5f82bdc73b23ef2c0378c3f4f5",
                 4, 1, (1640, 1632, 761)),
}
COUNTS = ("down_down", "down_up", "up_down", "up_up")
FIELDS = ("campaign", "topology", "lag_s", "mask", "epochs", "links", *COUNTS)
MASKS = ("adjacent", "capable", "adjacent_full")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def matrices(data, suffix, epochs, nodes, technologies):
    import numpy as np

    top, adj, tech = (data[key + suffix] for key in ("TopMat", "AdjMat", "TechMat"))
    if technologies == 1:  # MATLAB omits the trailing singleton dimension.
        top, tech = top[..., None], tech[..., None]
    for kind, array, shape in (("topology", top, (epochs, nodes, nodes, technologies)),
                               ("adjacency", adj, (epochs, nodes, nodes)),
                               ("technology", tech, (epochs, nodes, technologies))):
        require(array.shape == shape and np.isin(array, (0, 1)).all(),
                f"invalid {kind} dimensions or nonbinary data for {suffix}")
    require((adj == adj[0]).all() and (tech == tech[0]).all(),
            f"changing configuration within topology {suffix}")
    return top, adj, tech


def pair_rows(campaign, topology, top, adj, tech, lags=LAGS_SECONDS, *, full_top=None):
    import numpy as np

    first_technology = tech[0, :, 0].astype(bool)
    capable = first_technology[:, None] & first_technology[None, :]
    np.fill_diagonal(capable, False)
    masks = {"adjacent": capable & adj[0].astype(bool), "capable": capable}
    if full_top is not None:
        masks["adjacent_full"] = masks["adjacent"]
    for mask, selected in masks.items():
        source = full_top if mask == "adjacent_full" else top
        availability = source[:, :, :, 0][:, selected]
        epochs, links = availability.shape
        require(links > 0, f"no usable links in {campaign} topology {topology}")
        for lag in lags:
            require(0 < lag < epochs, f"invalid lag in {campaign} topology {topology}")
            codes = 2 * availability[:-lag] + availability[lag:]
            counts = np.bincount(codes.ravel(), minlength=4)
            yield dict(zip(FIELDS, (campaign, topology, lag, mask, epochs, links, *map(int, counts))))


def extract(path):
    import numpy as np
    from scipy.io import loadmat

    with path.open("rb") as stream:
        require(hashlib.file_digest(stream, "sha256").hexdigest() == ARCHIVE_SHA256,
                "ASUNA archive differs from the pinned download")
    with ZipFile(path) as archive:
        for campaign, (member, digest, nodes, technologies, lengths) in CAMPAIGNS.items():
            source = archive.read("shared_measurements/" + member)
            require(hashlib.sha256(source).hexdigest() == digest, f"unexpected {campaign} MAT file")
            data = loadmat(io.BytesIO(source))
            segments = [matrices(data, str(index), epochs, nodes, technologies)
                        for index, epochs in enumerate(lengths, 1)]
            combined = {kind: data["Full" + kind] for kind in ("TopMat", "AdjMat", "TechMat")}
            # Check archive concatenation without imposing segment-level constancy on the whole campaign.
            full_top = None
            for kind, parts in zip(combined, zip(*segments)):
                full = combined[kind]
                if technologies == 1 and kind != "AdjMat":
                    full = full[..., None]
                concatenated = np.concatenate(parts)
                require(full.shape == concatenated.shape, f"{campaign} Full{kind} shape differs")
                differences = np.count_nonzero(full != concatenated)
                expected = 112 if (campaign, kind) == ("sesimbra", "TopMat") else 0
                require(differences == expected and np.isin(full, (0, 1)).all(),
                        f"{campaign} Full{kind} discrepancy changed")
                if kind == "TopMat":
                    full_top = np.split(full, np.cumsum(lengths)[:-1])
            for index, segment in enumerate(segments, 1):
                yield from pair_rows(campaign, index, *segment, full_top=full_top[index - 1])


def read_pairs(path):
    expected = {(campaign, topology, lag, mask): length
                for campaign, (_, _, _, _, lengths) in CAMPAIGNS.items()
                for topology, length in enumerate(lengths, 1)
                for lag in LAGS_SECONDS for mask in MASKS}
    rows = {}
    with path.open(newline="") as stream:
        reader = csv.DictReader(stream)
        require(tuple(reader.fieldnames or ()) == FIELDS, "incorrect pair inventory columns")
        for row in reader:
            key = row["campaign"], int(row["topology"]), int(row["lag_s"]), row["mask"]
            require(key in expected and key not in rows, f"duplicate or unexpected pair inventory {key}")
            epochs, links = int(row["epochs"]), int(row["links"])
            counts = tuple(int(row[name]) for name in COUNTS)
            require(epochs == expected[key] and links > 0 and min(counts) >= 0
                    and sum(counts) == (epochs - key[2]) * links, f"invalid pair counts for {key}")
            rows[key] = counts
    require(rows.keys() == expected.keys(), "missing topology, age or selection mask")
    return rows


def combine(records):
    return tuple(map(sum, zip(*records)))


def fit(counts):
    down_down, down_up, up_down, up_up = counts
    require(down_down + down_up > 0 and up_down + up_up > 0,
            "fitting requires both past states")
    return ((down_up + up_up) / sum(counts), down_up / (down_down + down_up), up_up / (up_down + up_up))


def evaluate(counts, forecast):
    down_down, down_up, up_down, up_up = counts
    total = sum(counts)
    constant, after_down, after_up = forecast
    def brier(down, up):
        return (down_down * down**2 + down_up * (1 - down)**2
                + up_down * up**2 + up_up * (1 - up)**2) / total
    return {
        "pairs": total,
        "availability": (down_up + up_up) / total,
        "availability_after_down": down_up / (down_down + down_up) if down_down + down_up else None,
        "availability_after_up": up_up / (up_down + up_up) if up_down + up_up else None,
        "brier_constant": brier(constant, constant),
        "brier_conditioned": brier(after_down, after_up),
        "brier_repeat_last": brier(0, 1),
        "brier_always_down": brier(0, 0),
    }


def compare(rows):
    results = {}
    for mask in MASKS:
        results[mask] = {}
        for lag in LAGS_SECONDS:
            training = combine(counts for (campaign, _, age, selection), counts in rows.items()
                               if campaign == "werbellin" and age == lag and selection == mask)
            test = {topology: counts for (campaign, topology, age, selection), counts in rows.items()
                    if campaign == "sesimbra" and age == lag and selection == mask}
            forecast = fit(training)
            results[mask][lag] = {
                "werbellin_fit": dict(zip(("constant", "after_down", "after_up"), forecast)),
                "werbellin_pairs": sum(training),
                "sesimbra": evaluate(combine(test.values()), forecast),
                "sesimbra_topologies": {topology: evaluate(counts, forecast) for topology, counts in test.items()},
            }
    return {"asuna_archive_sha256": ARCHIVE_SHA256, "primary_lag_s": 30, "results": results}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    extraction = commands.add_parser("extract", help="read the original publisher ZIP with NumPy and SciPy")
    extraction.add_argument("archive", type=Path)
    scoring = commands.add_parser("score", help="score aggregate pair counts with Python's standard library")
    scoring.add_argument("pairs", type=Path)
    args = parser.parse_args()
    if args.command == "extract":
        import sys

        writer = csv.DictWriter(sys.stdout, FIELDS, lineterminator="\n")
        rows = list(extract(args.archive))
        writer.writeheader()
        writer.writerows(rows)
    else:
        print(json.dumps(compare(read_pairs(args.pairs)), indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
