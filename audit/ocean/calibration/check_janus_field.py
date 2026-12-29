#!/usr/bin/env python3
"""Qualify normalized JANUS field evidence with a frozen, grouped holdout."""

import argparse
import bisect
import hashlib
import itertools
import json
import math
import re
from collections import Counter, defaultdict
from os import fstat
from pathlib import Path

from check_asko import crc8

PROFILE = {
    "id": "janus-v4-band-a-baseline-mean",
    "edition": "ANEP-87 A v2",
    "packet_version": 4,
    "frame_bits": 64,
    "model_payload_bits": 64,
    "center_hz": 11520,
    "bandwidth_hz": 4160,
    "preamble_ns": 200_000_000,
    "header_ns": 0,
    "data_ns": 900_000_000,
    "wake_tones": False,
    "cargo": False,
    "modulation": "FH-BFSK",
    "encoding": "1/2 convolutional, K=9, interleaved",
    "statistic": "whole-frame band-and-time mean linear SNIR",
}
FRAME_NS = PROFILE["preamble_ns"] + PROFILE["data_ns"]
ALPHA, TOLERANCE = 0.05, 0.10
EVIDENCE_ROLES = {
    "acquisition", "rights", "profile", "decoder_vectors", "clock", "eligibility", "snir", "groups",
}
FRAME_HEX = re.compile(r"[0-9a-f]{16}")
SHA256 = re.compile(r"[0-9a-f]{64}")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    def unique_keys(pairs):
        result = dict(pairs)
        require(len(result) == len(pairs), f"{path.name}: duplicate JSON key")
        return result

    data = path.read_bytes()
    return json.loads(data, object_pairs_hook=unique_keys), digest(data)


def write(path, value):
    data = (json.dumps(value, sort_keys=True, indent=2, allow_nan=False) + "\n").encode()
    with path.open("xb") as stream:
        stream.write(data)
    return digest(data)


def fields(value, expected, label):
    require(isinstance(value, dict) and value.keys() == set(expected.split()), f"{label}: unexpected fields")


def token(value):
    return isinstance(value, str) and bool(value.strip()) and value == value.strip() and "\0" not in value


def finite(value):
    return type(value) in (int, float) and math.isfinite(value)


def integer(value, minimum=0):
    return type(value) is int and value >= minimum


def valid_frame(frame):
    require(isinstance(frame, str) and FRAME_HEX.fullmatch(frame), "expected 8 frame bytes in lowercase hex")
    raw = bytes.fromhex(frame)
    return crc8(raw[:7]) == raw[-1]


def verify_evidence(directory, evidence):
    require(isinstance(evidence, dict) and evidence.keys() == EVIDENCE_ROLES, "missing or unexpected evidence role")
    root = directory.resolve()
    stage_paths = {root / name for name in (
        "design.json", "inventory.json", "frozen.json", "calibration.json", "predictor.json", "holdout.json", "results.json",
    )}
    stage_files = set()
    for path in stage_paths:
        try:
            stat = path.stat()
        except FileNotFoundError:
            continue
        stage_files.add((stat.st_dev, stat.st_ino))
    digests = {}
    for role, entry in evidence.items():
        fields(entry, "file sha256", role)
        require(token(entry["file"]) and not Path(entry["file"]).is_absolute(), f"{role}: expected relative file")
        path = (root / entry["file"]).resolve()
        require(path.is_relative_to(root) and path not in stage_paths, f"{role}: expected a separate acquisition artifact")
        require(isinstance(entry["sha256"], str) and SHA256.fullmatch(entry["sha256"]), f"{role}: invalid SHA-256")
        if path not in digests:
            with path.open("rb") as stream:
                stat = fstat(stream.fileno())
                require((stat.st_dev, stat.st_ino) not in stage_files, f"{role}: expected a separate acquisition artifact")
                digests[path] = hashlib.file_digest(stream, "sha256").hexdigest()
        require(digests[path] == entry["sha256"], f"{role}: evidence digest mismatch")


def read_design(design):
    fields(design, "schema collection kind population license profile sensitivity_dbm max_clock_error_ns max_tx_error_ns "
                   "bin_edges_db group_aliases evidence decoder_version", "design")
    require(design["schema"] == "ardora-janus-field-v1", "unknown design schema")
    require(design["kind"] in ("field", "synthetic"), "unknown acquisition kind")
    require(all(token(design[name]) for name in ("collection", "population", "license", "decoder_version")),
            "missing design provenance")
    require(design["profile"] == PROFILE, "profile mismatch")
    require(finite(design["sensitivity_dbm"]) and integer(design["max_clock_error_ns"]) and
            integer(design["max_tx_error_ns"]), "invalid sensitivity, clock or transmit timing bound")
    edges = design["bin_edges_db"]
    require(isinstance(edges, list) and len(edges) >= 4 and all(map(finite, edges)) and
            all(a < b for a, b in itertools.pairwise(edges)), "invalid bin edges")
    centers = [a / 2 + b / 2 for a, b in itertools.pairwise(edges)]
    require(all(a < c < b for (a, b), c in zip(itertools.pairwise(edges), centers)), "unrepresentable bin centers")
    aliases = design["group_aliases"]
    require(isinstance(aliases, dict) and aliases and all(token(a) and token(g) for a, g in aliases.items()),
            "invalid acquisition group aliases")
    groups = sorted(set(aliases.values()), key=lambda g: (digest((design["collection"] + "\0" + g).encode()), g))
    first_holdout = len(groups) * 3 // 5
    split = {g: "calibration" if i < first_holdout else "holdout" for i, g in enumerate(groups)}
    return edges, centers, split


def offer_inventory(design, inventory):
    fields(inventory, "offers attempts", "inventory")
    require(isinstance(inventory["offers"], list) and inventory["offers"], "missing offer ledger")
    aliases = design["group_aliases"]
    expected, starts, offer_ids, tx_locators, used_aliases = {}, set(), set(), set(), set()
    for offer in inventory["offers"]:
        fields(offer, "group offer source receivers scheduled_ns tx_start_ns tx_duration_ns tx_frame_hex tx_evidence "
                      "profile_id no_transmission_reason", "offer")
        alias, offer_id, source = (offer[name] for name in ("group", "offer", "source"))
        require(all(map(token, (alias, offer_id, source))) and alias in aliases, "unknown offer identity or group alias")
        used_aliases.add(alias)
        group = aliases[alias]
        require((group, offer_id) not in offer_ids, "duplicate scheduled offer")
        offer_ids.add((group, offer_id))
        receivers = offer["receivers"]
        require(isinstance(receivers, list) and receivers and all(map(token, receivers)) and
                len(set(receivers)) == len(receivers) and source not in receivers, "invalid scheduled receivers")
        require(integer(offer["scheduled_ns"]) and token(offer["tx_evidence"]), "missing offer timing/evidence")
        require(offer["tx_evidence"] not in tx_locators, "duplicate scheduled offer evidence locator")
        tx_locators.add(offer["tx_evidence"])
        require(offer["profile_id"] == PROFILE["id"], "offer profile mismatch")
        start = offer["tx_start_ns"]
        if start is None:
            require(offer["tx_frame_hex"] is None and offer["tx_duration_ns"] is None and
                    token(offer["no_transmission_reason"]),
                    "missing documented no-transmission reason")
        else:
            require(integer(start) and offer["no_transmission_reason"] is None, "invalid transmit record")
            duration = offer["tx_duration_ns"]
            require(integer(duration, 1) and abs(duration - FRAME_NS) <= design["max_tx_error_ns"],
                    "transmitted baseline duration mismatch")
            frame = offer["tx_frame_hex"]
            require(valid_frame(frame) and int(frame[0], 16) == PROFILE["packet_version"], "transmitted CRC/version mismatch")
            require((source, start) not in starts, "duplicate physical transmitter start")
            starts.add((source, start))
        for receiver in receivers:
            key = (group, receiver, offer_id)
            expected[key] = offer
    require(used_aliases == aliases.keys(), "missing scheduled acquisition group alias")
    return expected


def attempt_snir(design, offer, row, key):
    """Return dB for an independently eligible attempt, None for a known exclusion."""
    reason = row["ineligible_reason"]
    start = offer["tx_start_ns"]
    if start is None:
        require(reason == "not_transmitted", f"{key}: missing no-transmission exclusion")
        require(all(row[k] is None for k in ("arrival_ns", "clock_error_ns", "listened_full_frame", "band_matches",
                    "earlier_attempt_active", "min_signal_dbm", "mean_snir_linear")), f"{key}: unexpected receive inputs")
        return None

    for flag in ("listened_full_frame", "band_matches", "earlier_attempt_active"):
        require(type(row[flag]) is bool, f"{key}: unknown eligibility ({flag})")
    require(integer(row["arrival_ns"], start) and integer(row["clock_error_ns"]) and
            row["clock_error_ns"] <= design["max_clock_error_ns"], f"{key}: invalid or uncertain arrival alignment")
    require(row["min_signal_dbm"] is None or finite(row["min_signal_dbm"]), f"{key}: invalid received signal power")
    if not row["listened_full_frame"]:
        expected = "receiver_unavailable"
    elif not row["band_matches"]:
        expected = "band_mismatch"
    elif row["earlier_attempt_active"]:
        expected = "earlier_attempt"
    else:
        require(finite(row["min_signal_dbm"]), f"{key}: unknown received signal power")
        expected = "below_sensitivity" if row["min_signal_dbm"] < design["sensitivity_dbm"] else None
    require(reason == expected, f"{key}: exclusion disagrees with receiver inputs")
    if expected is not None:
        require(row["mean_snir_linear"] is None, f"{key}: unexpected statistic for an excluded attempt")
        return None
    ratio = row["mean_snir_linear"]
    require(finite(ratio) and ratio > 0, f"{key}: missing or invalid whole-frame mean linear SNIR")
    return 10 * math.log10(ratio)


def half_width(group_counts, bins):
    total = sum(group_counts.values())
    effective = total ** 2 / sum(count ** 2 for count in group_counts.values())
    return math.sqrt(math.log(2 * bins / ALPHA) / (2 * effective)), effective


def verify_attempt_windows(windows):
    for receiver_windows in windows.values():
        by_latest_start = sorted(receiver_windows, key=lambda window: window[1])
        earlier_windows = iter(by_latest_start)
        earlier = next(earlier_windows, None)
        latest_guaranteed_end = -math.inf
        for earliest_start, latest_start, _, key in sorted(receiver_windows):
            # Only windows with a guaranteed earlier start can block this one.
            while earlier is not None and earlier[1] < earliest_start:
                latest_guaranteed_end = max(latest_guaranteed_end, earlier[2])
                earlier = next(earlier_windows, None)
            require(latest_guaranteed_end <= latest_start, f"{key}: eligible attempt overlaps an earlier eligible attempt")


def prepare(directory):
    design, design_hash = read(directory / "design.json")
    inventory, inventory_hash = read(directory / "inventory.json")
    edges, centers, split = read_design(design)
    linear_edges = [10 ** (db / 10) for db in edges]
    linear_centers = [10 ** (db / 10) for db in centers]
    require(all(0 < lo < mid < hi for (lo, hi), mid in zip(itertools.pairwise(linear_edges), linear_centers)),
            "bin boundaries are indistinguishable as linear SNIR")
    # Compare against canonical linear boundaries. A round trip through log10 can
    # put a ratio computed from an exact midpoint just outside its dB endpoint.
    exact_db = dict(zip(linear_edges + linear_centers, edges + centers))
    expected = offer_inventory(design, inventory)
    require(isinstance(inventory["attempts"], list), "missing receiver inventory")
    counts, seen, attempts, rx_groups = Counter(), set(), {}, {}
    windows = defaultdict(list)
    selections = {p: [[] for _ in centers] for p in ("calibration", "holdout")}
    for row in inventory["attempts"]:
        fields(row, "group receiver offer arrival_ns clock_error_ns listened_full_frame band_matches earlier_attempt_active "
                    "min_signal_dbm mean_snir_linear ineligible_reason rx_evidence", "receiver inventory")
        key = (row["group"], row["receiver"], row["offer"])
        require(all(map(token, key)) and key in expected and key not in seen, f"{key}: unexpected or duplicate attempt")
        require(token(row["rx_evidence"]), f"{key}: missing receiver evidence locator")
        offer = expected[key]
        if offer["tx_start_ns"] is not None:
            locator_group = rx_groups.setdefault(row["rx_evidence"], key[0])
            require(locator_group == key[0], f"{key}: receiver evidence locator shared across acquisition groups")
        seen.add(key)
        snir = attempt_snir(design, offer, row, key)
        if snir is None:
            counts[row["ineligible_reason"]] += 1
            continue
        ratio = row["mean_snir_linear"]
        snir = exact_db.get(ratio, snir)
        require(linear_edges[0] <= ratio <= linear_edges[-1], f"{key}: SNIR outside declared bins")
        part = split[key[0]]
        attempts[key] = (snir, offer["tx_frame_hex"])
        arrival, error = row["arrival_ns"], row["clock_error_ns"]
        minimum_duration = max(0, offer["tx_duration_ns"] - design["max_tx_error_ns"])
        windows[key[1]].append((arrival - error, arrival + error, arrival - error + minimum_duration, key))
        if part == "holdout" and not linear_centers[0] <= ratio <= linear_centers[-1]:
            counts["excluded_holdout_outer_half_bins"] += 1
            continue
        bin_index = min(len(centers) - 1, bisect.bisect_right(linear_edges, ratio) - 1)
        selections[part][bin_index].append(key)
    require(seen == expected.keys(), "missing receiver inventory row for a scheduled offer")
    verify_attempt_windows(windows)
    counts["scheduled"] = len(seen)
    counts["eligible"] = len(attempts)
    counts["ineligible"] = len(seen) - len(attempts)

    group_totals = Counter(split.values())
    require(all(group_totals[p] >= 20 for p in selections), "too few independent groups in a split")
    support = []
    for bin_index, (calibration, holdout) in enumerate(zip(selections["calibration"], selections["holdout"])):
        calibration_groups = Counter(key[0] for key in calibration)
        holdout_groups = Counter(key[0] for key in holdout)
        require(len(calibration) >= 30 and len(holdout) >= 30 and
                len(calibration_groups) >= 10 and len(holdout_groups) >= 10,
                f"bin {bin_index}: insufficient bin support")
        half, effective = half_width(holdout_groups, len(centers))
        require(half <= TOLERANCE, f"bin {bin_index}: insufficient effective holdout groups ({effective:.3f})")
        support.append({"calibration_attempts": len(calibration), "calibration_groups": len(calibration_groups),
                        "holdout_attempts": len(holdout), "holdout_groups": len(holdout_groups),
                        "effective_holdout_groups": effective, "half_width": half})
    frozen = {
        "schema": design["schema"], "collection": design["collection"], "kind": design["kind"],
        "design_sha256": design_hash, "inventory_sha256": inventory_hash,
        "checker_sha256": digest(Path(__file__).read_bytes()),
        "crc_implementation_sha256": digest(Path(__file__).with_name("check_asko.py").read_bytes()),
        "groups": split, "group_counts": dict(group_totals), "counts": dict(counts),
        "bin_centers_db": centers, "bin_support": support, "family_alpha": ALPHA, "tolerance": TOLERANCE,
    }
    return design, frozen, attempts, selections


def read_outcomes(directory, part, split, attempts):
    rows, checksum = read(directory / f"{part}.json")
    require(isinstance(rows, list), f"{part}: expected outcome array")
    expected = {key for key in attempts if split[key[0]] == part}
    failures, statuses = {}, Counter()
    for row in rows:
        fields(row, "group receiver offer detected rx_frame_hex crc_ok reason decode_evidence", part)
        key = (row["group"], row["receiver"], row["offer"])
        require(all(map(token, key)) and key in expected and key not in failures,
                f"{key}: unexpected, duplicate or wrong-split outcome")
        require(type(row["detected"]) is bool and token(row["decode_evidence"]), f"{key}: missing detection/evidence")
        frame = row["rx_frame_hex"]
        if frame is None:
            status = "no_frame" if row["detected"] else "no_detection"
            require(row["crc_ok"] is None, f"{key}: CRC result without a frame")
        else:
            valid_crc = valid_frame(frame)
            require(row["detected"] and type(row["crc_ok"]) is bool and row["crc_ok"] == valid_crc,
                    f"{key}: detection/CRC disagrees with received bytes")
            if not valid_crc:
                status = "bad_crc"
            elif frame != attempts[key][1]:
                status = "wrong_frame"
            else:
                status = "decoded"
        require(row["reason"] == status, f"{key}: missing or inconsistent decode outcome")
        failures[key] = int(status != "decoded")
        statuses[status] += 1
        statuses["detected"] += row["detected"]
    require(failures.keys() == expected, f"{part}: missing outcome for eligible attempt")
    return failures, dict(statuses), checksum


def fit_predictor(directory, frozen, frozen_hash, attempts, calibration):
    failures, statuses, checksum = read_outcomes(directory, "calibration", frozen["groups"], attempts)
    return {
        "schema": frozen["schema"], "frozen_sha256": frozen_hash, "calibration_sha256": checksum,
        "calibration_counts": statuses, "knot_db": frozen["bin_centers_db"],
        "per": [sum(failures[key] for key in keys) / len(keys) for keys in calibration],
        "constant_per": sum(failures.values()) / len(failures),
    }


def predict(x, knots, per):
    require(knots[0] <= x <= knots[-1], "lookup outside supported midpoint domain")
    right = bisect.bisect_right(knots, x)
    if right == len(knots):
        return per[-1]
    left = right - 1
    fraction = (x - knots[left]) / (knots[right] - knots[left])
    return per[left] * (1 - fraction) + per[right] * fraction


def evaluate(directory, frozen, predictor, predictor_hash, attempts, holdout):
    failures, statuses, checksum = read_outcomes(directory, "holdout", frozen["groups"], attempts)
    compared = [(failures[key], predict(attempts[key][0], predictor["knot_db"], predictor["per"]))
                for keys in holdout for key in keys]
    success_count = sum(not failed for failed, _ in compared)
    require(success_count >= 5 and len(compared) - success_count >= 5, "insufficient holdout outcome variation")
    bins = []
    for index, keys in enumerate(holdout):
        support = frozen["bin_support"][index]
        observed = sum(failures[key] for key in keys) / len(keys)
        predicted = math.fsum(predict(attempts[key][0], predictor["knot_db"], predictor["per"])
                             for key in keys) / len(keys)
        residual = observed - predicted
        half = support["half_width"]
        bins.append({**support, "observed_per": observed, "mean_prediction": predicted,
                     "residual": residual, "interval": [residual - half, residual + half],
                     "within_tolerance": abs(residual) + half <= TOLERANCE})
    equivalent = all(b["within_tolerance"] for b in bins)
    return {
        "collection": frozen["collection"], "kind": frozen["kind"], "frozen_sha256": predictor["frozen_sha256"],
        "predictor_sha256": predictor_hash, "holdout_sha256": checksum, "counts": frozen["counts"],
        "holdout_counts": statuses, "holdout_compared": len(compared), "bins": bins,
        "holdout_brier": math.fsum((y - p) ** 2 for y, p in compared) / len(compared),
        "holdout_constant_brier": math.fsum((y - predictor["constant_per"]) ** 2 for y, _ in compared) / len(compared),
        "supported_domain_db": [predictor["knot_db"][0], predictor["knot_db"][-1]],
        "equivalent_on_observed_mix": equivalent,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("freeze", "fit", "evaluate"))
    parser.add_argument("directory", type=Path)
    parser.add_argument("--frozen-sha256")
    parser.add_argument("--predictor-sha256")
    args = parser.parse_args()
    directory = args.directory
    name = {"freeze": "frozen.json", "fit": "predictor.json", "evaluate": "results.json"}[args.stage]
    try:
        require(not (directory / name).exists(), f"{name} already exists")
        design, frozen, attempts, selections = prepare(directory)
        if args.stage == "freeze":
            verify_evidence(directory, design["evidence"])
            result = frozen
        else:
            saved, frozen_hash = read(directory / "frozen.json")
            require(frozen_hash == args.frozen_sha256 and saved == frozen, "frozen design/inventory/checker mismatch")
            predictor = fit_predictor(directory, frozen, frozen_hash, attempts, selections["calibration"])
            if args.stage == "fit":
                result = predictor
            else:
                saved, predictor_hash = read(directory / "predictor.json")
                require(predictor_hash == args.predictor_sha256 and saved == predictor, "frozen predictor/calibration mismatch")
                result = evaluate(directory, frozen, saved, predictor_hash, attempts, selections["holdout"])
        checksum = write(directory / name, result)
    except (OSError, ValueError, OverflowError) as error:
        parser.exit(2, f"{args.stage}: {error}\n")
    print(f"{checksum}  {name}")
    return int(args.stage == "evaluate" and not result["equivalent_on_observed_mix"])


if __name__ == "__main__":
    raise SystemExit(main())
