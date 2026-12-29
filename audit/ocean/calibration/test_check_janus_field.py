"""Discriminating checks and a reproducible synthetic JANUS import fixture."""

import argparse
import copy
import json
import random
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import check_janus_field as gate
import export_janus_profile as exporter

HERE = Path(__file__).resolve().parent
VALID_BASELINE = "4201020000000011"  # JanusBaselineFormat_1.test fixed baseline bytes.
OTHER_VALID_BASELINE = "42010200000001" + f"{gate.crc8(bytes.fromhex('42010200000001')):02x}"


def fixture(group_count=2100):
    """Assemble normalized records. All hardware and acquisition values are invented."""
    group_names = [f"cast{i:04}" for i in range(group_count)]
    design = {
        "schema": "ardora-janus-field-v1", "collection": "janus-field-import-control-v1", "kind": "synthetic",
        "population": "synthetic independent groups used to exercise the importer", "license": "synthetic test data",
        "decoder_version": "synthetic fixture (no waveform decoding)", "profile": dict(gate.PROFILE),
        "max_clock_error_ns": 10_000, "max_tx_error_ns": 1_000, "sensitivity_dbm": -90,
        "bin_edges_db": [-3, -1, 1, 3], "group_aliases": {g: g for g in group_names}, "evidence": {},
    }
    _, centers, split = gate.read_design(design)
    inventory = {"offers": [], "attempts": []}
    outcomes = {"calibration": [], "holdout": []}
    rng = random.Random(5901)
    rates = [0.8, 0.55, 0.2]
    for i, group in enumerate(group_names):
        for j, x in enumerate([-2, 0, 2, None, None]):
            if x is not None and i % 20 == 0:
                x = [-2.5, 0.5, 2.5][j]
            start = (i * 5 + j) * 2_000_000_000
            offer = f"transmit-{j}"
            transmitted = j != 4
            inventory["offers"].append({
                "group": group, "offer": offer, "source": "tx", "receivers": ["rx"],
                "scheduled_ns": start, "tx_start_ns": start if transmitted else None,
                "tx_duration_ns": gate.FRAME_NS if transmitted else None,
                "tx_frame_hex": VALID_BASELINE if transmitted else None,
                "tx_evidence": f"synthetic-transmitter/{group}/{offer}", "profile_id": gate.PROFILE["id"],
                "no_transmission_reason": None if transmitted else "synthetic withheld transmission",
            })
            inventory["attempts"].append({
                "group": group, "offer": offer, "receiver": "rx", "arrival_ns": start + 80_000_000 if transmitted else None,
                "clock_error_ns": 5_000 if transmitted else None, "listened_full_frame": (x is not None) if transmitted else None,
                "band_matches": True if transmitted else None, "earlier_attempt_active": False if transmitted else None,
                "min_signal_dbm": -90 if x is not None else None, "mean_snir_linear": 10 ** (x / 10) if x is not None else None,
                "ineligible_reason": None if x is not None else ("receiver_unavailable" if transmitted else "not_transmitted"),
                "rx_evidence": f"synthetic-capture/{group}/{offer}",
            })
            if x is not None:
                probability = gate.predict(max(-2, min(x, 2)), centers, rates)
                draw = rng.random()
                if draw < 0.05:
                    status, frame, crc = "no_detection", None, None
                elif draw < 0.10:
                    status, frame, crc = "no_frame", None, None
                elif draw < 0.15:
                    status, frame, crc = "wrong_frame", OTHER_VALID_BASELINE, True
                elif draw < probability:
                    status, frame, crc = "bad_crc", VALID_BASELINE[:-2] + "10", False
                else:
                    status, frame, crc = "decoded", VALID_BASELINE, True
                outcomes[split[group]].append({
                    "group": group, "receiver": "rx", "offer": offer, "detected": status != "no_detection",
                    "rx_frame_hex": frame, "crc_ok": crc, "reason": status, "decode_evidence": f"synthetic-decoder/{group}/{offer}",
                })
    return design, inventory, outcomes


def write_fixture(directory, group_count=2100):
    directory.mkdir()
    design, inventory, outcomes = fixture(group_count)
    path = directory / "synthetic-evidence.txt"
    path.write_text("Synthetic importer control. No field acquisitions or waveform decoding.\n", encoding="utf-8")
    design["evidence"] = {
        role: {"file": path.name, "sha256": gate.digest(path.read_bytes())} for role in gate.EVIDENCE_ROLES
    }
    gate.write(directory / "design.json", design)
    gate.write(directory / "inventory.json", inventory)
    for part, rows in outcomes.items():
        gate.write(directory / f"{part}.json", rows)


class JanusFieldTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name) / "dataset"

    def stage(self, stage, *args, status=0):
        result = subprocess.run(
            [sys.executable, str(HERE / "check_janus_field.py"), stage, str(self.directory), *args],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, status, result.stderr)
        return result.stdout.split()[0] if status == 0 else result.stderr

    def replace(self, name, data):
        (self.directory / name).unlink()
        gate.write(self.directory / name, data)

    def test_end_to_end_and_staged_seals(self):
        write_fixture(self.directory)
        calibration_path = self.directory / "calibration.json"
        holdout_path = self.directory / "holdout.json"
        calibration = calibration_path.read_bytes()
        holdout = holdout_path.read_bytes()
        calibration_path.unlink()
        holdout_path.unlink()
        frozen = self.stage("freeze")
        calibration_path.write_bytes(calibration)
        predictor = self.stage("fit", "--frozen-sha256", frozen)

        # A changed calibration input must fail before any attempt to open holdout.
        calibration_path.write_bytes(calibration + b"\n")
        error = self.stage("evaluate", "--frozen-sha256", frozen, "--predictor-sha256", predictor, status=2)
        self.assertIn("predictor/calibration mismatch", error)
        calibration_path.write_bytes(calibration)
        holdout_path.write_bytes(holdout)
        self.stage("evaluate", "--frozen-sha256", frozen, "--predictor-sha256", predictor)
        result, _ = gate.read(self.directory / "results.json")
        self.assertEqual(result["kind"], "synthetic")
        self.assertTrue(result["equivalent_on_observed_mix"])
        self.assertEqual(result["counts"]["scheduled"], 10500)
        self.assertEqual(result["counts"]["eligible"], 6300)
        self.assertEqual(result["counts"]["ineligible"], 4200)
        self.assertGreater(result["counts"]["excluded_holdout_outer_half_bins"], 0)
        self.assertGreater(result["holdout_counts"]["no_detection"], 0)
        self.assertGreater(result["holdout_counts"]["wrong_frame"], 0)
        self.assertGreater(result["holdout_counts"]["bad_crc"], 0)
        self.assertLess(result["holdout_brier"], result["holdout_constant_brier"])
        results_digest = gate.digest((self.directory / "results.json").read_bytes())
        output = self.directory.parent / "synthetic-export"
        exporter.export(self.directory, output, frozen, predictor, results_digest)
        metadata = dict(line.split("=", 1) for line in (output / "janus-per.profile").read_text().splitlines())
        table = (output / "janus-per.csv").read_bytes()
        self.assertEqual(metadata["kind"], "synthetic")
        self.assertEqual(metadata["sensitivityDbm"], "-90")
        self.assertEqual(metadata["outOfRange"], "error")
        self.assertEqual(metadata["tableSha256"], gate.digest(table))
        predictor_data, _ = gate.read(self.directory / "predictor.json")
        rows = [line.split(",") for line in table.decode().splitlines()[1:]]
        self.assertEqual([float(row[0]) for row in rows], predictor_data["knot_db"])
        self.assertEqual([float(row[1]) for row in rows], predictor_data["per"])
        with self.assertRaisesRegex(ValueError, "results/holdout mismatch"):
            exporter.export(self.directory, self.directory.parent / "bad-export", frozen, predictor, "0" * 64)
        self.assertFalse((self.directory.parent / "bad-export").exists())
        error = self.stage("evaluate", "--frozen-sha256", frozen, "--predictor-sha256", predictor, status=2)
        self.assertIn("results.json already exists", error)

    def test_predecode_inventory_and_asko_profile_mismatch(self):
        design, inventory, _ = fixture(2)
        baseline = copy.deepcopy(inventory)
        askö, _ = gate.read(HERE / "asko-results.json")
        self.assertEqual(askö["ardora_u59"]["confirmed_frames_matching_version_and_duration"], 0)
        first = inventory["offers"][0]
        first["tx_duration_ns"] = 550_208_000
        with self.assertRaisesRegex(ValueError, "baseline duration mismatch"):
            gate.offer_inventory(design, inventory)
        first["tx_duration_ns"] = gate.FRAME_NS
        old_header = bytes.fromhex("32010200000000")
        first["tx_frame_hex"] = old_header.hex() + f"{gate.crc8(old_header):02x}"
        with self.assertRaisesRegex(ValueError, "CRC/version mismatch"):
            gate.offer_inventory(design, inventory)

        attempt = baseline["attempts"][0]
        offer = baseline["offers"][0]
        self.assertAlmostEqual(gate.attempt_snir(design, offer, attempt, "test"), -2.5)
        for field, altered, error in (
                ("mean_snir_linear", None, "missing or invalid"),
                ("mean_snir_linear", float("nan"), "missing or invalid"),
                ("listened_full_frame", None, "unknown eligibility"),
                ("clock_error_ns", 10_001, "uncertain arrival"),
                ("min_signal_dbm", -91, "exclusion disagrees")):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, error):
                gate.attempt_snir(design, offer, {**attempt, field: altered}, "test")
        self.assertIsNone(gate.attempt_snir(design, offer, {**attempt, "min_signal_dbm": -91,
            "ineligible_reason": "below_sensitivity", "mean_snir_linear": None}, "test"))

    def test_missing_receiver_row_and_aliased_duplicate(self):
        write_fixture(self.directory, 2)
        inventory, _ = gate.read(self.directory / "inventory.json")
        inventory["attempts"].pop()
        self.replace("inventory.json", inventory)
        with self.assertRaisesRegex(ValueError, "missing receiver inventory"):
            gate.prepare(self.directory)
        design, inventory, _ = fixture(2)
        design["group_aliases"]["copy-of-cast0000"] = "cast0000"
        inventory["offers"].append({**inventory["offers"][0], "group": "copy-of-cast0000"})
        with self.assertRaisesRegex(ValueError, "duplicate scheduled offer"):
            gate.offer_inventory(design, inventory)

    def test_physical_evidence_reuse_across_split(self):
        write_fixture(self.directory, 5)
        design, _ = gate.read(self.directory / "design.json")
        inventory, _ = gate.read(self.directory / "inventory.json")
        _, _, split = gate.read_design(design)
        first = inventory["offers"][0]
        other_index = next(i for i, offer in enumerate(inventory["offers"]) if
                           split[offer["group"]] != split[first["group"]])
        other = inventory["offers"][other_index]
        tx_evidence = other["tx_evidence"]
        other["tx_evidence"] = first["tx_evidence"]
        with self.assertRaisesRegex(ValueError, "duplicate scheduled offer evidence locator"):
            gate.offer_inventory(design, inventory)
        other["tx_evidence"] = tx_evidence

        inventory["attempts"][other_index]["rx_evidence"] = inventory["attempts"][0]["rx_evidence"]
        self.replace("inventory.json", inventory)
        with self.assertRaisesRegex(ValueError, "receiver evidence locator shared across acquisition groups"):
            gate.prepare(self.directory)

    def test_overlapping_eligible_receiver_attempts(self):
        write_fixture(self.directory, 2)
        inventory, _ = gate.read(self.directory / "inventory.json")
        inventory["attempts"][1]["arrival_ns"] = inventory["attempts"][0]["arrival_ns"] + 80_000_000
        inventory["offers"][1].update(scheduled_ns=80_000_000, tx_start_ns=80_000_000)
        self.replace("inventory.json", inventory)
        with self.assertRaisesRegex(ValueError, "eligible attempt overlaps an earlier eligible attempt"):
            gate.prepare(self.directory)

        # Timestamp uncertainty prevents ordering the starts. The verifier
        # also permits a start exactly at the earlier guaranteed end.
        gate.verify_attempt_windows({"rx": [(0, 10, 100, "first"), (5, 15, 105, "uncertain")]})
        gate.verify_attempt_windows({"rx": [(0, 10, 100, "first"), (90, 100, 190, "boundary")]})

    def test_support_uses_groups_and_clips_holdout(self):
        counts = dict.fromkeys(range(239), 10000)
        self.assertGreater(gate.half_width(counts, 3)[0], gate.TOLERANCE)
        counts[239] = counts[0]
        self.assertLessEqual(gate.half_width(counts, 3)[0], gate.TOLERANCE)
        counts[0] *= 10000
        self.assertGreater(gate.half_width(counts, 3)[0], gate.TOLERANCE)
        write_fixture(self.directory, 600)
        # 240 groups before clipping, fewer in the edge bins afterwards.
        self.assertIn("insufficient effective holdout groups", self.stage("freeze", status=2))

    def test_outcome_join_rejects_split_leakage_and_crc_lies(self):
        self.directory.mkdir()
        _, _, partitions = fixture(5)
        rows = partitions["holdout"]
        outcome = rows[0]
        key = (outcome["group"], outcome["receiver"], outcome["offer"])
        attempts = {key: (0, VALID_BASELINE)}
        split = {key[0]: "holdout"}
        gate.write(self.directory / "holdout.json", [])
        with self.assertRaisesRegex(ValueError, "missing outcome"):
            gate.read_outcomes(self.directory, "holdout", split, attempts)
        self.replace("holdout.json", [outcome, outcome])
        with self.assertRaisesRegex(ValueError, "duplicate or wrong-split"):
            gate.read_outcomes(self.directory, "holdout", split, attempts)
        self.replace("holdout.json", [partitions["calibration"][0]])
        with self.assertRaisesRegex(ValueError, "wrong-split"):
            gate.read_outcomes(self.directory, "holdout", split, attempts)
        self.replace("holdout.json", [{**outcome, "detected": True, "rx_frame_hex": VALID_BASELINE[:-2] + "10", "crc_ok": True}])
        with self.assertRaisesRegex(ValueError, "CRC disagrees"):
            gate.read_outcomes(self.directory, "holdout", split, attempts)

    def test_source_digest_blocks_freeze(self):
        write_fixture(self.directory)
        (self.directory / "synthetic-evidence.txt").write_text("Altered acquisition history.\n")
        self.assertIn("evidence digest mismatch", self.stage("freeze", status=2))

    def test_source_artifact_cannot_alias_stage_file(self):
        write_fixture(self.directory)
        design, _ = gate.read(self.directory / "design.json")
        holdout = self.directory / "holdout.json"
        alias = self.directory / "outcome-alias.json"
        alias.hardlink_to(holdout)
        design["evidence"]["groups"] = {"file": alias.name, "sha256": gate.digest(holdout.read_bytes())}
        self.replace("design.json", design)
        self.assertIn("expected a separate acquisition artifact", self.stage("freeze", status=2))

    def test_heldout_shift_fails_equivalence(self):
        write_fixture(self.directory)
        frozen = self.stage("freeze")
        predictor = self.stage("fit", "--frozen-sha256", frozen)
        holdout, _ = gate.read(self.directory / "holdout.json")
        for row in holdout:
            if row["offer"] == "transmit-2":
                row.update(detected=False, rx_frame_hex=None, crc_ok=None, reason="no_detection")
        self.replace("holdout.json", holdout)
        self.stage("evaluate", "--frozen-sha256", frozen, "--predictor-sha256", predictor, status=1)
        result, _ = gate.read(self.directory / "results.json")
        self.assertFalse(result["equivalent_on_observed_mix"])
        self.assertFalse(result["bins"][2]["within_tolerance"])
        results_digest = gate.digest((self.directory / "results.json").read_bytes())
        with self.assertRaisesRegex(ValueError, "holdout equivalence failed"):
            exporter.export(self.directory, self.directory.parent / "failed-export", frozen, predictor, results_digest)

    def test_interpolation_and_domain(self):
        self.assertAlmostEqual(gate.predict(-1, [-2, 0, 2], [0.8, 0.5, 0.1]), 0.65)
        self.assertEqual(gate.predict(2, [-2, 0, 2], [0.8, 0.5, 0.1]), 0.1)
        with self.assertRaisesRegex(ValueError, "outside supported"):
            gate.predict(2.5, [-2, 0, 2], [0.8, 0.5, 0.1])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Write the synthetic JANUS import fixture")
    parser.add_argument("directory", type=Path)
    write_fixture(parser.parse_args().directory)
