"""Check the evidence chain without requiring the private archive."""
import csv
import hashlib
import json
import math
from pathlib import Path
import tempfile
import re
import subprocess
import unittest
from unittest.mock import patch

from campaign import DRIVER_CASES
from check_standards import EVIDENCE, LOOKUP, ROOT, check_index, check_index_inventory, lookup_clauses, pins, table


class ClauseLookupTest(unittest.TestCase):
    requests = [("janus", "2.1.1"), ("rfc791", "3.2")]
    nodes = ["anep-87-a-v2:clause:2.1.1", "rfc791:clause:3.2"]

    @patch("check_standards.subprocess.run")
    def test_batch_checks_order_count_and_identity(self, run):
        run.return_value = subprocess.CompletedProcess([], 0, "\n".join(self.nodes), "")
        self.assertEqual(lookup_clauses(ROOT, self.requests), self.nodes)
        self.assertEqual(run.call_args.args[0], [LOOKUP, "check-clauses", "janus", "2.1.1", "rfc791", "3.2"])
        self.assertEqual(run.call_args.kwargs["env"]["ARDORA_STANDARDS_ROOT"], str(ROOT))
        for nodes in (self.nodes[:1], self.nodes + self.nodes):
            run.return_value = subprocess.CompletedProcess([], 0, "\n".join(nodes), "")
            with self.assertRaisesRegex(ValueError, "clause results"):
                lookup_clauses(ROOT, self.requests)
        pin = next(pin for pin in pins() if pin[0] == "janus")
        for node in (self.nodes[1], "anep-87-a-v2:clause:2.1.10"):
            with self.assertRaisesRegex(ValueError, "wrong document or clause"):
                check_index(ROOT, *pin, node)

    @patch("check_standards.subprocess.check_output")
    @patch("check_standards.subprocess.run")
    def test_legacy_lookup_only_on_usage_error(self, run, individual):
        run.return_value = subprocess.CompletedProcess([], 1, "", "")
        with self.assertRaises(subprocess.CalledProcessError):
            lookup_clauses(ROOT, self.requests)
        individual.assert_not_called()
        run.return_value = subprocess.CompletedProcess([], 2, "", "")
        individual.side_effect = [f"{node}  p1  Title\n\nBody" for node in self.nodes]
        self.assertEqual(lookup_clauses(ROOT, self.requests), self.nodes)
        self.assertEqual([call.args[0] for call in individual.call_args_list],
                         [[LOOKUP, key, "get", "clause", clause] for key, clause in self.requests])


class StandardsTest(unittest.TestCase):
    def test_index_inventory_drift(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory)
            edition = archive / "standard/family/edition"
            edition.mkdir(parents=True)
            index = archive / "processed/example/corpus.json"
            index.parent.mkdir(parents=True)
            source = archive / "example.txt"
            source.write_bytes(b"example")
            digest = hashlib.sha256(source.read_bytes()).hexdigest()
            index.write_text(json.dumps({"documents": [{"document_id": "example", "source_sha256": digest}]}))
            pins = edition / "sources.csv"
            pin = f"example,example.txt,processed/example/corpus.json,{digest}\n"
            pins.write_text("document_id,source,manifest,source_sha256\n" + pin)

            def check():
                check_index_inventory(archive, archive / "standard")

            check()
            extra = archive / "processed/corpus.json"
            extra.write_text(index.read_text())
            with self.assertRaisesRegex(ValueError, "Unmapped indexes.*processed/corpus.json"):
                check()
            extra.unlink()
            source.write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "source differs"):
                check()
            index.write_text(index.read_text().replace("example", "other"))
            with self.assertRaisesRegex(ValueError, "document identity"):
                check()
            index.unlink()
            with self.assertRaisesRegex(ValueError, "missing indexes.*processed/example"):
                check()
            pins.write_text(pins.read_text() + pin)
            with self.assertRaisesRegex(ValueError, "duplicate edition"):
                check()

    def test_inventory(self):
        sources = list(pins())
        self.assertEqual(len({name for _, name, *_ in sources}), len(sources))
        self.assertEqual(sum(key == "—" for key, *_ in sources), 2)
        keys = [key for key, *_ in sources if key != "—"]
        self.assertCountEqual(keys, "ais ais5 channels rr18 vdes msc593 ieee754 janus bpv7 tcpcl rfc791 rfc1122 rfc3561 rfc3626 rfc8259 rfc9172 rfc9173 rfc9713 rfc9758".split())
        for key, name, pages, clause, digest in sources:
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
            if key != "—":
                self.assertTrue(name.endswith((".pdf", ".txt")) and pages.isdigit() and clause != "—")

    def test_published_digests(self):
        digests = {key: digest for key, _, _, _, digest in pins()}
        janus = (EVIDENCE / "protocol/janus/standards.md").read_text()
        self.assertIn(digests["janus"], janus)
        catalog = EVIDENCE / "standard/itu/r-m2092-2/catalog.md"
        expected = {"M.2092-2 recommendation PDF": "vdes", "M.1371-5 recommendation PDF": "ais5",
                    "M.1371-6 recommendation PDF": "ais", "2024 Radio Regulations Volume 2 PDF": "rr18"}
        self.assertEqual(dict(table(catalog, "Pinned source")),
                         {title: f"`{digests[key]}`" for title, key in expected.items()})

    def test_evidence(self):
        profiles = [
            ("ais", "ais", ["itu/r-m1371-6"]),
            ("vdes", "vdes", ["itu/r-m2092-2", "imo/msc-593-111", "itu/r-m1371-5", "itu/r-m1084-5"]),
            ("maritime", "maritime", ["ieee/754-2019"]),
            ("acoustic", "acoustic", ["rfc/rfc791", "rfc/rfc1122", "rfc/rfc3561", "rfc/rfc3626", "rfc/rfc8259"]),
            ("janus", "janus", ["nato/anep-87-a-v2"]),
            ("bpv7", "dtn", ["rfc/rfc9171", "rfc/rfc9172", "rfc/rfc9173", "rfc/rfc9174", "rfc/rfc9713", "rfc/rfc9758"]),
        ]
        statement_links = []
        fixture_links = []
        for protocol, model, editions in profiles:
            with self.subTest(protocol=protocol):
                statements, fixtures = self.check_chain(protocol, model, editions)
                statement_links.extend((protocol, *row) for row in statements)
                fixture_links.extend((protocol, *row) for row in fixtures)
        self.check_inventory("statement-features.csv", ["protocol", "statement", "feature"], statement_links)
        self.check_inventory("check-fixtures.csv", ["protocol", "check", "fixture", "runs"], fixture_links)

    def check_inventory(self, filename, columns, actual):
        with (EVIDENCE.parent / "audit" / filename).open(encoding="utf-8", newline="") as stream:
            reader = csv.reader(stream)
            self.assertEqual(next(reader), columns)
            expected = [tuple(row) for row in reader]
        self.assertEqual(len(expected), len(set(expected)), f"Duplicate entry in {filename}")
        self.assertCountEqual(actual, expected, filename)

    def check_chain(self, protocol, model, editions):
        base = EVIDENCE / "protocol" / protocol
        statements = []
        for edition in editions:
            path = EVIDENCE / "standard" / edition / "catalog.md"
            if protocol == "janus":
                ids = re.findall(r"^## (ANEP87-AV2-\S+)$", path.read_text(), re.M)
            else:
                ids = [row[0] for row in table(path, "ID")]
            self.assertTrue(ids, edition)
            statements.extend(ids)
        features = list(table(base / "features.md", "Feature"))
        checks = list(table(base / "checks.md", "Check"))
        for identifiers in (statements, [r[0] for r in features], [r[0] for r in checks]):
            self.assertTrue(identifiers)
            self.assertEqual(len(identifiers), len(set(identifiers)))
        column = 2 if protocol == "janus" else 1
        statement_links = [(item, row[0]) for row in features for item in row[column].split(", ")]
        self.assertEqual(set(statements), {item for item, _ in statement_links})
        ledger = EVIDENCE / "model" / model / "coverage.md"
        selected = list(table(ledger, "Feature"))
        expected = {(feature, check) for check, names, _ in checks for feature in names.split(", ")}
        actual = {(row[0], check) for row in selected for check in row[1].split(", ")}
        self.assertEqual(expected, actual)
        self.assertEqual({row[0] for row in features}, {row[0] for row in selected})
        fixture_links = []
        if protocol == "janus":
            declared = {row[0] for row in checks}
            for fixture, count, check, _ in table(ledger, "Fixture"):
                path, available = self.fixture_runs(ledger, fixture)
                self.assertEqual(int(count), len(available), fixture)
                fixture_links.extend((key, path, count) for key in check.split(", "))
                if check not in {"Private experiment", "Lifecycle"}:
                    self.assertLessEqual(set(check.split(", ")), declared)
        else:
            for _, check, fixture, runs, boundary in selected:
                self.assertTrue(boundary)
                if fixture == "Open":
                    self.assertEqual(runs, "—")
                    path = "Open"
                else:
                    path, available = self.fixture_runs(ledger, fixture)
                    self.assertRegex(runs, r"^\d+(–\d+)?$")
                    limits = list(map(int, runs.split("–")))
                    self.assertLessEqual(limits[0], limits[-1], fixture)
                    for number in range(limits[0], limits[-1] + 1):
                        self.assertIn(number, available, fixture)
                fixture_links.append((check, path, runs))
        return statement_links, fixture_links

    def fixture_runs(self, ledger, fixture):
        link = re.fullmatch(r"\[([^]]+)\]\(([^)]+\.(?:test|py|sh))\)", fixture)
        self.assertIsNotNone(link, fixture)
        path = (ledger.parent / link[2]).resolve()
        self.assertEqual(link[1], path.stem)
        relative = path.relative_to(ROOT).as_posix()
        if path.suffix in {".py", ".sh"}:
            self.assertIn(relative, DRIVER_CASES)
            self.assertTrue(path.is_file())
            return relative, range(len(DRIVER_CASES[relative]))
        return relative, self.run_range(path.read_text(), path.name)

    def run_range(self, source, name):
        # Independent dimensions multiply the run count. Parallel
        # variables ("! case") follow it without multiplying the run count.
        sweeps = []
        for values in re.findall(r"\$\{\w+\s*=\s*([^}]+)\}", source):
            if "!" in values:
                continue
            # OMNeT++ concatenates literals and inclusive ranges. Repeated
            # seeds still identify separate runs on different occupancy maps.
            count = 0
            for item in values.split(","):
                value = item.strip()
                self.assertTrue(value, name)
                if ".." in value:
                    bounds = re.fullmatch(r"(\d+)\.\.(\d+)", value)
                    self.assertIsNotNone(bounds, name)
                    self.assertLessEqual(int(bounds[1]), int(bounds[2]), name)
                    count += int(bounds[2]) - int(bounds[1]) + 1
                else:
                    count += 1
            sweeps.append(count)
        total = math.prod(sweeps)
        self.assertGreater(total, 0, name)
        selection = re.search(r"^%extraargs:.*?\s-r\s+(\S+)", source, re.M)
        if not selection:
            return set(range(total))
        selected = set()
        for part in selection[1].split(","):
            self.assertRegex(part, r"^\d+(\.\.\d+)?$", name)
            limits = list(map(int, part.split("..")))
            self.assertLessEqual(limits[0], limits[-1], name)
            self.assertLess(limits[-1], total, name)
            selected.update(range(limits[0], limits[-1] + 1))
        return selected

    def test_run_selection(self):
        self.assertEqual(self.run_range("seed-set = ${seed=0,0,1..3,2..3}", "ranges"), set(range(7)))
        for invalid in ("1..0", "0,1..", "0,,2"):
            with self.assertRaises(AssertionError):
                self.run_range("seed-set = ${seed=" + invalid + "}", "invalid")
        source = "*.mode = ${case=a,b,c}\n*.bit = ${flag=0,0,1 ! case}\n"
        self.assertEqual(self.run_range(source + "*.band = ${channel=A,B}", "product"), set(range(6)))
        self.assertEqual(self.run_range(source + "%extraargs: -r 1..2", "subset"), {1, 2})
        self.assertEqual(self.run_range(source + "%extraargs: -r 0,2", "gap"), {0, 2})
        self.assertEqual(self.run_range(source + "%extraargs: -r 0..1,2", "mixed"), {0, 1, 2})
        with self.assertRaises(AssertionError):
            self.run_range(source + "%extraargs: -r 0..1,3", "outside")
        with self.assertRaises(AssertionError):
            self.run_range(source + "%extraargs: -r 0..3", "outside")
