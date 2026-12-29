#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Screen the recorded Askö inventory and public SODAC schedule before PER fitting."""

import argparse
from collections import Counter
import hashlib
import json
from math import ceil, log, sqrt
from pathlib import Path

from check_asko import audit
from check_janus_field import ALPHA, FRAME_NS, PROFILE, TOLERANCE, read, require

ASKO_SHA256 = "89b7f2f24945a40b97e7482f3099cd8c7a7818e4660af2e8ee0ca72030c2b598"
SODAC_CYCLES = 80  # One MF JANUS offer per cycle, per descriptor Table III and Fig. 3.
SODAC_RECEIVERS = 2
MIN_BINS = 3
MIN_ATTEMPTS_PER_BIN = 30


def best_case(group_count, receiver_attempts_per_group, bins=MIN_BINS):
    """Necessary support test assuming independent, equally weighted groups."""
    require(type(group_count) is int and group_count > 0 and type(receiver_attempts_per_group) is int and
            receiver_attempts_per_group > 0 and type(bins) is int and bins >= MIN_BINS, "invalid screening design")
    calibration_groups = 3 * group_count // 5
    holdout_groups = group_count - calibration_groups
    max_holdout_attempts = holdout_groups * receiver_attempts_per_group
    factor = log(2 * bins / ALPHA) / 2
    half_width = sqrt(factor / holdout_groups)
    minimum_groups = ceil(factor / TOLERANCE**2)
    return {
        "bins": bins,
        "optimistic_calibration_groups": calibration_groups,
        "optimistic_holdout_groups": holdout_groups,
        "optimistic_holdout_receiver_attempts": max_holdout_attempts,
        "minimum_holdout_attempts": bins * MIN_ATTEMPTS_PER_BIN,
        "minimum_equally_weighted_holdout_groups_per_bin": minimum_groups,
        "best_case_simultaneous_half_width": half_width,
        "can_meet_minimum_attempt_count": max_holdout_attempts >= bins * MIN_ATTEMPTS_PER_BIN,
        "can_meet_precision_even_at_zero_residual": half_width <= TOLERANCE,
    }


def asko_inventory(report):
    require(report["archive_sha256"] == ASKO_SHA256, "unexpected Askö archive digest")
    versions, durations = Counter(), Counter()
    known = matches = 0
    for run in report["deployments"].values():
        for modem in run["logs"].values():
            known += modem.get("tx_valid_baseline_confirmed", 0)
            matches += modem.get("tx_matches_ardora_version_and_duration", 0)
            for key, count in modem.items():
                if key.startswith("tx_version_"):
                    versions[int(key.removeprefix("tx_version_"))] += count
                if key.startswith("tx_duration_us_"):
                    durations[int(key.removeprefix("tx_duration_us_"))] += count
    require(known == sum(versions.values()) == sum(durations.values()), "Askö baseline inventory counts disagree")
    require(all(type(count) is int and count >= 0 for count in (*versions.values(), *durations.values(), matches)),
            "invalid Askö counts")
    require(matches <= min(versions[PROFILE["packet_version"]], durations[FRAME_NS // 1000]),
            "Askö profile matches exceed the version or duration count")
    capacity = report["ardora_u59"]
    require(capacity["required_packet_version"] == PROFILE["packet_version"] and
            capacity["required_baseline_duration_us"] * 1000 == FRAME_NS and
            capacity["confirmed_frames_matching_version_and_duration"] == matches and
            capacity["reported_deployments"] == len(report["deployments"]),
            "Askö inventory does not correspond to the current receiver profile")
    require(capacity["eligible_paired_attempts"] == 0, "Askö eligibility claim changed and needs field review")
    return {"archive_sha256": ASKO_SHA256, "confirmed_frames": known, "packet_versions": dict(versions),
            "recorded_durations_us": dict(durations), "matching_version_and_duration": matches,
            "qualified_eligible_attempts": capacity["eligible_paired_attempts"],
            "reported_deployments": capacity["reported_deployments"],
            "best_case_simultaneous_half_width": best_case(capacity["reported_deployments"], 1)[
                "best_case_simultaneous_half_width"],
            "field_per_fit": "blocked: no verified matching waveform and eligible whole-frame measurements"}


def screen(asko):
    return {
        "receiver": {"profile": PROFILE, "duration_ns": FRAME_NS, "family_alpha": ALPHA,
                     "absolute_per_residual_tolerance": TOLERANCE},
        "asko": asko_inventory(asko),
        "sodac_mf": {"source_doi": "10.21227/3aa6-4k33", "scheduled_cycles": SODAC_CYCLES,
                     "receivers_per_cycle": SODAC_RECEIVERS, "listed_reference_duration_ns": 1_100_000_000,
                     "listed_reference_sample_rate_hz": 96_000,
                     "transmit_and_receive_file_access": "IEEE DataPort sign-in required",
                     "packet_version_from_raw_transmission": None, "verified_eligible_attempts": None,
                     "optimistic_design": best_case(SODAC_CYCLES, SODAC_RECEIVERS),
                     "field_per_fit": "blocked: unverified frame identity and insufficient independent support"},
        "update_receiver_parameters": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--asko-report", type=Path, help="recorded raw-log import result")
    source.add_argument("--asko-archive", type=Path, help="rerun the importer on the original ZIP")
    args = parser.parse_args()
    if args.asko_archive:
        with args.asko_archive.open("rb") as stream:
            require(hashlib.file_digest(stream, "sha256").hexdigest() == ASKO_SHA256,
                    "Askö archive differs from the pinned download")
        report = audit(args.asko_archive)
    else:
        report, _ = read(args.asko_report)
    print(json.dumps(screen(report), indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
