"""Reproduce the maritime exercises and measure paired acoustic and scaling runs."""

import argparse
import csv
import hashlib
from importlib import metadata as package_metadata
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile
import time
from execution import execute_isolated
from evidence import (validate_campaign, validate_context, validate_workload, validate_inputs,
                      result_metadata, run_key, compare_observations, digest)


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

TUTORIAL = ROOT / "tutorials/maritime"
CAPSTONE = ROOT / "showcases/maritimecapstone"
CONSTELLATION = ROOT / "showcases/vdes/constellation"
SWARM = ROOT / "showcases/maritimeswarm"
SUITES = ["python", "tutorial", "integration", "extensions", "missions", "contacts", "native", "benchmark", "scale", "live"]
STUDIES = {
    "navigation": (
        ("fusion", "underwaterranging", ("fusion.ini",), "check_fusion.py", ()),
        ("adaptive-fusion", "underwaterranging", ("adaptive-fusion.ini",), "check_adaptive_fusion.py", ()),
        ("waypoint-navigation", "underwaterranging", ("waypoint-navigation.ini",), "check_waypoint_navigation.py", ()),
        ("anchor-selection", "underwaterranging", ("anchor-selection.ini",), "check_anchor_selection.py", ()),
    ),
    "cooperation": (
        ("cooperation", "maritimecooperation", ("omnetpp.ini",), "check_cooperation.py", ()),
        ("observations", "maritimecooperation", ("observations.ini",), "check_observations.py", ()),
        ("formation-docking", "maritimecooperation", ("formation-docking.ini",), "check_formation_docking.py", ()),
        ("energy-shared-dock", "maritimecooperation", ("energy-shared-dock.ini",), "check_energy_shared_dock.py", ()),
        ("fleet", "maritimecooperation", ("fleet-tasks.ini", "fleet-formation.ini"), "check_fleet.py", ()),
        ("adaptive-dock", "maritimecooperation", (("adaptive-reliable-dock.ini", "adaptive-rounding.ini"),),
         "check_adaptive_reliable_dock.py", ("--complete",)),
    ),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def validate_study_groups(groups, campaigns):
    expected = [set((g,) if isinstance(g, str) else g) for g in groups]
    actual = [{Path(row["ini"]).name for row in rows} for rows in campaigns]
    require(expected == actual, "Missing, duplicate or unexpected study campaign group")


def source_state(root):
    # A release can be unpacked inside an unrelated repository. Never borrow
    # the enclosing checkout's revision or report an unchecked archive as clean.
    if (root / ".git").exists():
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
        status = subprocess.check_output(["git", "status", "--short"], cwd=root, text=True).splitlines()
        return revision, status
    marker = root / "ARDORA-TREE"
    require(marker.is_file(), "Expected an ARDORA checkout or reference archive with ARDORA-TREE")
    tree = marker.read_text().strip()
    require(re.fullmatch(r"[0-9a-f]{40}(?:[0-9a-f]{24})?", tree), "Invalid ARDORA-TREE identifier")
    return "tree:" + tree, ["Source archive, local changes not checked"]


def run_command(command, cwd, log, *, report_fixture_failures=False):
    print(f"{cwd.relative_to(ROOT) if cwd.is_relative_to(ROOT) else cwd}  {' '.join(command)}", flush=True)
    if report_fixture_failures:
        # Show failed worker headers as they arrive. Keep every byte of the
        # combined output in the category log, including compiler diagnostics.
        with log.open("wb", buffering=0) as stream, \
                subprocess.Popen(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as result:
            for line in result.stdout:
                stream.write(line)
                if re.fullmatch(rb"--- .+\.test \(exit -?[1-9]\d*\)\n", line):
                    print(f"{line.decode(errors='replace').rstrip()} — see {log}", flush=True)
    else:
        with log.open("w") as stream:
            result = subprocess.run(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT)
    require(result.returncode == 0, f"exit {result.returncode} — see {log}")


def check_batch(files, durations, log):
    completed = [json.loads(line) for line in durations.read_text().splitlines()]
    require(sorted(r["fixture"] for r in completed) == files and all(r["exit"] == 0 for r in completed),
            f"Missing, duplicate or failed fixture in {durations}")
    # opp_test returns success for a skipped test. Each worker runs one file.
    summaries = re.findall(r"^PASS: 1 +FAIL: 0 +ERROR: 0 +EXPECTEDFAIL: 0 +SKIPPED: 0$", log.read_text(), re.M)
    require(len(summaries) == len(files), f"Missing pass or skipped fixture in {log}")


class Results:
    """Keep recorded numeric strings for equality checks, including empty vectors."""

    def __init__(self, path, config, seed):
        self.path = path
        self.data = {}
        self.attrs = {}
        runs = set()
        csv.field_size_limit(64 * 1024 * 1024)
        with path.open(newline="") as stream:
            # scavetool's attribute rows dominate large exports. Avoid allocating
            # dictionaries for every attribute: only five columns are needed
            # for most rows, while vector samples remain exact strings.
            rows = csv.reader(stream)
            columns = {name: index for index, name in enumerate(next(rows))}
            field = columns.__getitem__
            run, kind_index = field("run"), field("type")
            for row in rows:
                runs.add(row[run])
                kind = row[kind_index]
                if kind == "runattr":
                    self.attrs[row[field("attrname")]] = row[field("attrvalue")]
                elif kind in ("scalar", "vector", "histogram"):
                    module = row[field("module")].partition(".")[2]
                    key = (kind, module, row[field("name")])
                    require(key not in self.data, f"{path} duplicates {key}")
                    if kind == "vector":
                        self.data[key] = (row[field("vectime")], row[field("vecvalue")])
                    elif kind == "histogram":
                        self.data[key] = row[field("mean")]
                    else:
                        self.data[key] = row[field("value")]
        require(len(runs) == 1 and self.data, f"{path} requires exactly one nonempty run")
        self.run_id = runs.pop()
        for name, value in (("configname", config), ("runnumber", "0"), ("seedset", str(seed))):
            require(self.attrs.get(name) == value, f"{path} expected {name}={value}")

    def scalar(self, module, name):
        return float(self.data["scalar", module, name])

    def vector(self, module, name):
        times, values = self.data["vector", module, name]
        samples = list(zip(map(float, times.split()), map(float, values.split()), strict=True))
        require(samples and all(math.isfinite(t) and math.isfinite(v) for t, v in samples)
                and all(a[0] <= b[0] for a, b in zip(samples, samples[1:])),
                f"{self.path} missing or invalid vector {module}.{name}")
        return samples

    def check(self, module, name, expected, tolerance=0):
        actual = self.scalar(module, name)
        require(abs(actual - expected) <= tolerance,
                f"{self.path} {module}.{name} expected {expected}, found {actual}")

    def compare(self, other):
        changed = sorted(key for key in self.data.keys() | other.data.keys()
                         if self.data.get(key) != other.data.get(key))
        require(not changed, f"{self.path} differs from {other.path} on {changed[:5]}")


class Suite:
    def __init__(self, output, mode, jobs=1):
        self.output = output
        self.mode = mode
        self.measurements = []
        self.jobs = jobs
        self.study_results = {}

    def run_studies(self, suite):
        require(not sys.flags.optimize and not os.environ.get("PYTHONOPTIMIZE"), "Study checkers require Python assertions")
        for name, folder, inis, checker, options in STUDIES[suite]:
            study = self.output / name
            study.mkdir()
            paths = []
            report = dict(campaigns=[], checker=checker, status="incomplete")
            self.study_results[name] = report
            try:
                # Each separate INI group gets its own campaign. A grouped
                # selector can combine multiple INIs for one checker input.
                for group in inis:
                    names = (group,) if isinstance(group, str) else group
                    path = study / (group.removesuffix(".ini") if isinstance(group, str) else "combined")
                    selector = f"^showcases/{folder}/(?:" + "|".join(map(re.escape, names)) + "):"
                    command = [sys.executable, str(HERE / "campaign.py"), str(path), "--mode", self.mode,
                               "--jobs", str(self.jobs), "--pattern", selector]
                    report["campaigns"].append(str(path.relative_to(self.output)))
                    run_command(command, ROOT, study / (path.name + ".log"))
                    rows = validate_campaign(path, self.mode)
                    require({Path(row["ini"]).name for row in rows} == set(names),
                            f"{path}: missing required INI group")
                    paths.append(path)
                command = [sys.executable, str(ROOT / "showcases" / folder / checker), *options, *map(str, paths)]
                report["checker_command"] = command
                start = time.monotonic()
                try:
                    run_command(command, ROOT / "showcases" / folder, study / "checker.log")
                finally:
                    report["checker_s"] = time.monotonic() - start
                report["status"] = "passed"
            finally:
                (self.output / "studies.json").write_text(json.dumps(self.study_results, indent=2))

    def run(self, folder, config, label=None, overrides=(), seed=0, measure=False):
        label = label or config
        directory = self.output / label
        # An explicit INI list replaces the implicit omnetpp.ini. Resolve
        # paths before changing the working directory.
        overrides = list(overrides)
        inis = []
        for index, option in enumerate(overrides[:-1]):
            if option in ("-f", "-n"):
                path = (folder / overrides[index + 1]).resolve()
                overrides[index + 1] = str(path)
                if option == "-f":
                    inis.append(path)
        if not inis:
            inis.append(folder / "omnetpp.ini")
            overrides.extend(("-f", str(inis[0])))
        command = [str(ROOT / "bin/ardora"), "--" + self.mode, "-u", "Cmdenv",
                   "-c", config, "-r", "0", f"--seed-set={seed}", f"--result-dir={directory}",
                   *overrides]
        rss = directory / "peak-kib.txt"
        if measure:
            command = ["/usr/bin/time", "-f", "%M", "-o", str(rss), *command]
        log = directory / "simulation.log"
        start = time.monotonic()
        outcome = execute_isolated(command, inis[0], ROOT, directory, None, inis[1:])
        seconds = time.monotonic() - start
        (directory / "command.json").write_text(json.dumps({"cwd": outcome.get("cwd"),
                                                              "original_cwd": str(folder), "argv": command}))
        require(outcome["status"] == 0, f"exit {outcome['status']} — see {log}")
        completed = re.search(r"Simulation time limit reached -- at t=([0-9.]+)s, event #(\d+)", log.read_text())
        require(completed, f"missing simulation time limit in {log}")
        files = sorted(directory.glob("*.sca")) + sorted(directory.glob("*.vec"))
        csv_path = directory / "results.csv"
        export_start = time.monotonic()
        run_command(["opp_scavetool", "export", "-F", "CSV-R", "-x", "precision=17",
                     "-f", "type =~ scalar OR type =~ vector OR type =~ histogram",
                     "-o", str(csv_path), *map(str, files)], folder, directory / "export.log")
        results = Results(csv_path, config, seed)
        record = dict(label=label, config=config, seed=seed, simulation_s=float(completed[1]),
                      events=int(completed[2]), wall_s=seconds,
                      staging_s=outcome["staging_s"], execution_s=outcome["elapsed_s"],
                      export_s=time.monotonic() - export_start + outcome["export_s"],
                      peak_kib=int(rss.read_text()) if measure else None)
        self.measurements.append(record)
        (self.output / "runs.json").write_text(json.dumps(self.measurements, indent=2))
        return results

    def tutorial(self):
        far = "--*.buoy.mobility.initialX=3000m"
        for label, params, count, delay in [
                ("Step1", [], 3, 0.2055), ("Distant", [far], 3, 2.1888),
                ("Cutoff", [far, "--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm"], 0, None)]:
            result = self.run(TUTORIAL, "Step1", label, params)
            result.check("sensor.app[0]", "packetSent:count", 3)
            result.check("buoy.app[0]", "packetReceived:count", count)
            if delay is not None:
                mean = float(result.data["histogram", "buoy.app[0]", "endToEndDelay:histogram"])
                require(abs(mean - delay) <= 0.00005, f"{label} mean delay {mean} s")
        for label, params, count in [
                ("Step2", [], 3),
                ("QueueExpiry", ["--*.buoy.app[0].serviceInterval=5s", "--*.buoy.app[0].maxRecordAge=2s"], 2)]:
            result = self.run(TUTORIAL, "Step2", label, params)
            result.check("buoy.app[0]", "expiredInQueue", 3 - count)
            result.check("shore.app[0]", "unique", count)
            result.check("shore.app[0]", "uniquePayloadBytes", 10 * count)
        for label, params, sensor, buoy, sensor_used, buoy_used in [
                ("Step3", [], 997.17, 999.17, 4.45408, 1.97058),
                ("AcousticOnly", ['--*.sensor.app[0].opticalAvailability="40s 41s"'], 993.67, 998.82, 7.95096, 2.80608)]:
            result = self.run(TUTORIAL, "Step3", label, params)
            result.check("shore.app[0]", "unique", 3)
            for node, joules, used in (("sensor", sensor, sensor_used), ("buoy", buoy, buoy_used)):
                result.check(node + ".energyStorage", "residualEnergyCapacity:last", joules, 0.005)
                # The last battery sample precedes the end of the 18 s run.
                mean_power = result.scalar(node + ".energyStorage", "powerConsumption:timeavg")
                require(abs(18 * mean_power - used) < 0.00001, f"{label} {node} used {18 * mean_power} J")
        # Bracket the 10 uW on-axis threshold at 10 m (about 0.3273 per metre).
        for rate, count in [(0.32, 3), (0.34, 1)]:
            result = self.run(TUTORIAL, "Step3", f"Extinction-{rate}",
                              [f"--*.opticalMedium.pathLoss.extinctionCoefficient={rate}per_m"])
            result.check("sensor.app[0]", "generated", 3)
            result.check("buoy.app[0]", "accepted", count)
            result.check("shore.app[0]", "unique", count)
        step4 = self.run(TUTORIAL, "Step4")
        step4.check("buoy.app[0]", "dtnAdmitted", 3)
        step4.check("shore.app[1]", "unique", 3)
        arrivals = step4.vector("shore.app[1]", "observationDelay:vector")
        require(len(arrivals) == 3 and all(10 <= t < 14 and abs(t - age - creation) < 1e-8
                for (t, age), creation in zip(arrivals, (1, 4, 7))), "incorrect contact or observation ages")
        expiry = self.run(TUTORIAL, "Step4", "SinkExpiry", ["--*.shore.app[1].maxRecordAge=8s"])
        expiry.check("buoy.app[0]", "dtnAdmitted", 3)
        expiry.check("shore.app[1]", "unique", 2)
        expiry.check("shore.app[1]", "expiredAtDestination", 1)
        step4.compare(self.run(TUTORIAL, "Step5"))

    def integration(self):
        for mac, count in [("Unscheduled", 0), ("Fama", 0), ("TLohi", 9)]:
            result = self.run(CAPSTONE, "Contention" + mac)
            result.check("buoy.app[0]", "sinkUnique", count)
        mobile = self.run(CAPSTONE, "MobileLocalizedVbf")
        mobile.check("buoy.app[0]", "sinkUnique", 3)
        mobile.check("relay.app[0]", "estimateUnavailable", 0)
        mobile.vector("relay.rangingRadio", "transmissionState:vector")
        mobile.compare(self.run(CAPSTONE, "MobileLocalized3d"))
        control = self.run(CAPSTONE, "MobileUncompensatedVbf")
        control.check("buoy.app[0]", "sinkUnique", 0)
        control.check("relay.app[0]", "estimateUnavailable", 3)
        for name, count in [("ScheduledMule", 3), ("ScheduledMuleMissed", 0)]:
            result = self.run(SWARM, name)
            result.check("dataMule.app[0]", "accepted", 3)
            result.check("dataMule.app[0]", "queued", 3 - count)
            result.check("shore.app[1]", "unique", count)
        passes = self.run(CONSTELLATION, "ConstellationHandover")
        for index in range(2):
            mac = f"ship[{index}].satMac"
            passes.check(mac, "satelliteHandovers:last", 2)
            states = passes.vector(mac, "activeSatelliteId:vector")
            require([v for t, v in states] == [1, 0, 2, 0] and
                    60 <= states[0][0] < 64 and states[1][0] == 120 and
                    180 <= states[2][0] < 184 and states[3][0] == 240,
                    f"{mac} unexpected active board timeline {states}")
        passes.compare(self.run(CONSTELLATION, "Constellation3d"))
        delivered = self.run(CONSTELLATION, "ConstellationObservation")
        delivered.check("sat[0].satApp", "groundHandoffs", 1)
        delivered.check("groundRelay.app[1]", "dtnAdmitted", 1)
        delivered.check("shore.app[1]", "unique", 1)
        delivered.compare(self.run(CONSTELLATION, "ConstellationObservation3d"))
        for failure in ("Expired", "MissedContact"):
            result = self.run(CONSTELLATION, "ConstellationObservation" + failure)
            result.check("groundRelay.agent", "expired", 1)
            result.check("shore.app[1]", "unique", 0)

    def observatoryviii(self):
        """Check warning deadlines, storm recovery and endpoint evidence."""
        cmd = [sys.executable, "run.py", str(self.output / "observatoryviii"), "--jobs", str(self.jobs)]
        if self.mode == "debug":
            cmd.append("--debug")
        directory = ROOT / "showcases/observatoryviii"
        run_command(cmd, directory, self.output / "observatoryviii.log")
        run_command([sys.executable, "check.py", str(self.output / "observatoryviii")],
                    directory, self.output / "observatoryviii-controls.log")

    def observatoryvii(self):
        """Check matched alarm, power, transport and independent scoring controls."""
        cmd = [sys.executable, "run.py", str(self.output / "observatoryvii"), "--jobs", str(self.jobs)]
        if self.mode == "debug":
            cmd.append("--debug")
        directory = ROOT / "showcases/observatoryvii"
        run_command(cmd, directory, self.output / "observatoryvii.log")
        run_command([sys.executable, "check.py", str(self.output / "observatoryvii")],
                    directory, self.output / "observatoryvii-controls.log")

    def observatoryvi(self):
        """Check packet controls, seasonal links, the BPv7 codec and the scarcity model."""
        run_command([sys.executable, "check.py", "--mode", self.mode, "--jobs", str(self.jobs),
                     "--output", str(self.output / "observatoryvi")],
                    ROOT / "showcases/observatoryvi", self.output / "observatoryvi.log")

    def observatoryv(self):
        """Check dynamic collection, fusion, fleet controls and independent scoring."""
        run_command([sys.executable, "check.py", "--mode", self.mode, "--jobs", str(self.jobs),
                     "--output", str(self.output / "observatoryv")],
                    ROOT / "showcases/observatoryv", self.output / "observatoryv.log")

    def observatoryiv(self):
        """Check native collection and replay it over three simulated days."""
        native = ROOT / "showcases/nativeobservatory"
        window = self.output / "nativeobservatory"
        run_command([sys.executable, "check.py", "--mode", self.mode, "--output", str(window)],
                    native, self.output / "nativeobservatory.log")
        run_command([sys.executable, "mutations.py", str(window)], native, self.output / "mutations.log")
        run_command([sys.executable, "check.py", "--mode", self.mode, "--sites", str(window / "sites.csv"),
                     "--output", str(self.output / "observatoryiv")], ROOT / "showcases/observatoryiv",
                    self.output / "observatoryiv.log")

    def observatoryiii(self):
        """Deterministic packet path and mission controls used in CI."""
        folder = ROOT / "showcases" / "observatoryiii"
        run_command([sys.executable, "check.py", "--mode", self.mode, "--jobs", str(self.jobs),
                     "--output", str(self.output / folder.name)], folder, self.output / "observatoryiii.log")

    def coastal(self):
        """Run the specialist studies and observatory controls together."""
        for name, script in [("nativeocean", "check.py"), ("coastalchannel", "check.py"),
                             ("oceannavigation", "check.py"), ("maritimegatewayvde", "check_identity.py")]:
            options = ["--jobs", str(self.jobs)] if name == "nativeocean" else []
            run_command([sys.executable, script, "--mode", self.mode, *options, "--output", str(self.output / name)],
                        ROOT / "showcases" / name, self.output / (name + ".log"))
        self.observatoryiii()

    def ocean(self):
        from ocean import verify_ocean
        verify_ocean(self.output, self.mode, self.jobs, run_command)

    def extensions(self):
        for config, delivered, held in [("Baseline", 2, 0), ("Hold", 4, 0),
                                        ("ClockBias", 0, 0), ("ClockBiasHold", 0, 4)]:
            result = self.run(ROOT / "showcases/underwaterrouting/adaptive", config)
            result.check("source.app[0]", "sourceSubmitted", 4)
            result.check("relay.app[0]", "relaySubmitted", delivered)
            result.check("sink.app[0]", "sinkUnique", delivered)
            if config.endswith("Hold"):
                result.check("relay.app[0]", "noFixHeld", held)
        # The showcase checks own their capture schemas and end-to-end assertions.
        for name, folder, args in [
                ("janus", "janus", ["check-wake.py", "--mode", self.mode]),
                ("access", "maritimecapstone/access", ["accessstudy.py", str(self.output / "access"), "--mode", self.mode]),
                ("collection", "maritimeswarm", ["run-collection.py", str(self.output / "collection"), "--mode", self.mode]),
                ("gateway", "maritimegatewayvde/unified", ["check.py", str(self.output / "gateway"), "--run", self.mode]),
                ("ais", "ais/space", ["check.py", "--mode", self.mode, "--results", str(self.output / "ais")]),
                ("observatory", "maritimecapstone", ["observatory.py", str(self.output / "observatory"), "--run", "--mode", self.mode])]:
            run_command([sys.executable, *args], ROOT / "showcases" / folder, self.output / f"{name}.log")

    def contacts(self):
        """Hold the nominal contact budget fixed and delay each opening."""
        baseline = None
        summary = []
        for late in (0, 1, 2, 4, 6, 8, 12):
            for name, plan in [("Single", [(110, 122)]), ("Split", [(80, 86), (110, 116)])]:
                windows = [(a + late, b) for a, b in plan if a + late < b]
                spec = " ".join(f"0 {a} {b}" for a, b in windows)
                result = self.run(CAPSTONE, "Observatory", f"{name}-{late}",
                                  ["-f", "observatory.ini", f'--*.groundRelay.app[0].contacts="{spec}"'])
                with (result.path.parent / "Observatory-0.csv").open(newline="") as stream:
                    rows = list(csv.DictReader(stream))
                offers = [(r["origin"], r["timeSeconds"], r["recordHex"]) for r in rows if r["kind"] == "sent"]
                if baseline is None:
                    baseline = offers
                require(len(offers) == 6 and offers == baseline, "Contact change altered the workload")
                sensor = {wire for origin, _, wire in offers if origin == "42"}
                received = [(float(r["timeSeconds"]), r["recordHex"]) for r in rows if r["kind"] == "received"]
                # With one submission per second, each opening restarts from the
                # oldest retained bundle. The satellite record joins after 86 s.
                capacities = [min(5 if b == 86 else 6, b - a) for a, b in windows]
                unique = max(capacities, default=0)
                submitted = sum(capacities)
                result.check("groundRelay.agent", "accepted", 6)
                result.check("groundRelay.app[0]", "submitted", submitted)
                result.check("shore.agent", "duplicates", submitted - unique)
                result.check("shore.app[1]", "unique", unique)
                require(len(received) == unique and all(any(a <= time < b for a, b in windows)
                        for time, wire in received), "Unexpected contact receipts")
                first = min((time for time, wire in received if wire in sensor), default=None)
                summary.append(dict(plan=name, opening_delay_s=late, windows=windows, submitted=submitted,
                                    unique=unique, first_sensor_s=first))
        (self.output / "contacts.json").write_text(json.dumps(summary, indent=2))

    def missions(self):
        """Check live adaptation, feedback, modem controls and paired missions."""
        mode = ["--mode", self.mode]
        checks = [
            ("calibration", "acousticmodems/calibration", ["-m", "unittest", "-v", "testqualify", "test_evaluate"]),
            ("janus-battery", "janus/battery", ["check.py", *mode]),
            ("clock-calibration", "underwaterrouting/adaptive",
             ["check_calibration.py", str(self.output / "clock-calibration"), *mode]),
            ("delivery-feedback", "maritimecapstone/delivery",
             ["check.py", str(self.output / "delivery-feedback"), *mode]),
            ("online-access", "maritimecapstone/access",
             ["check_online.py", str(self.output / "online-access"), *mode]),
            ("online-gateway", "maritimegatewayvde/unified", ["check_online.py", *mode]),
            ("paired-missions", "maritimecapstone/missions",
             ["run.py", str(self.output / "paired-missions"), "--run", *mode]),
        ]
        for name, folder, args in checks:
            run_command([sys.executable, *args], ROOT / "showcases" / folder, self.output / f"{name}.log")

    def resilience(self):
        """Keep long simulations opt-in and fail if any expected fixture is missing or skipped."""
        files = ["tests/resilience/AisDay.test", "tests/resilience/DtnGatewayRecovery.test",
                 "tests/resilience/VdeTerRenewal.test"]
        durations = self.output / "resilience.jsonl"
        log = self.output / "resilience.log"
        run_command(["env", f"MODE={self.mode}", "tests/run-test", "--jobs", str(self.jobs),
                     "--keep-going", "--durations", str(durations), *files], ROOT, log)
        check_batch(files, durations, log)

    def native(self, select_only, batch=False, longest_first=None, shard=None, reuse_vdes_probes=False):
        failures = []
        for category in ("unit", "module", "protocol"):
            path = self.output / f"{category}.json"
            files = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "tests" / category).rglob("*.test"))
            if shard is not None:
                # Both runners must agree even if only one restored durations.
                # Assign by path so adding a fixture leaves other probes in their caches.
                files = [f for f in files if hashlib.sha256(f.encode()).digest()[0] % 2 == shard % 2]
            require(files, f"No {category} tests found")
            path.write_text(json.dumps({"selected": files}, indent=2))
            if not select_only:
                options = ["--jobs", str(self.jobs)]
                if batch:
                    if category == "protocol" and reuse_vdes_probes:
                        options.append("--reuse-vdes-probes")
                    if longest_first is not None:
                        options += ["--longest-first", str(longest_first)]
                    options += ["--keep-going", "--batch-generate", "--reuse-probe-rules", "--reuse-launcher", "--limit-ned",
                                "--durations", str(path.with_suffix(".jsonl"))]
                try:
                    run_command(["env", f"MODE={self.mode}", "tests/run-test", *options, *files],
                                ROOT, self.output / f"{category}.log", report_fixture_failures=batch)
                    if batch:
                        check_batch(files, path.with_suffix(".jsonl"), path.with_suffix(".log"))
                except ValueError as error:
                    if not batch:
                        raise
                    failures.append(str(error))
                    print(f"{category} failed — {error}", flush=True)
                    continue
            print(f"{category} {len(files)} files " + ("selected" if select_only else "executed"))
        require(not failures, "\n".join(failures))

    def python(self, live):
        folders = {ROOT / "examples/aisnmea"} if live else {HERE}
        if not live:
            for parent in ("showcases", "examples"):
                for path in (ROOT / parent).rglob("test*.py"):
                    if path.parent == ROOT / "examples/aisnmea" or {"results", "work"} & set(path.relative_to(ROOT).parts):
                        continue
                    if any(part.startswith(("ais", "acoustic", "maritime", "underwater", "syntheticacoustic",
                                            "dtncollection", "scheduledobservation", "vdes", "janus"))
                           for part in path.relative_to(ROOT).parts[:-1]):
                        folders.add(path.parent)
        total = skipped = 0
        for folder in sorted(folders):
            tests = [p.name for p in sorted(folder.glob("test*.py"))]
            log = self.output / ("-".join(folder.relative_to(ROOT).parts) + ".log")
            run_command([sys.executable, "-m", "unittest", "-v", *tests], folder, log)
            report = log.read_text()
            count = re.search(r"Ran ([1-9]\d*) tests? in", report)
            require(count, f"empty selection in {folder}")
            total += int(count[1])
            omissions = re.search(r"skipped=(\d+)", report)
            if omissions:
                skipped += int(omissions[1])
        print(f"Python tests: {total - skipped} run, {skipped} skipped")

    def benchmark(self, repetitions, sizes, precision=None, minimum_pairs=5):
        if precision is not None:
            from research import sequential_interval
            require(2 <= minimum_pairs <= repetitions, "invalid precision stopping design")
        summary = []
        for size in sizes:
            pairs = []
            for seed in range(repetitions):
                outcomes = {}
                for mac in (("Aloha", "Csma") if seed % 2 == 0 else ("Csma", "Aloha")):
                    result = self.run(HERE, mac, f"{mac}-{size}-{seed}",
                                      ["-n", ".", f"--*.numSensors={size}"], seed, True)
                    offers = [result.vector(f"sensor[{i}].app[0]", "packetSent:vector(packetBytes)")
                              for i in range(size)]
                    require(("scalar", f"sensor[{size}].app[0]", "packetSent:count") not in result.data,
                            "unexpected sensor population")
                    require(all(len(s) == 10 and all(length == 48 for _, length in s) for s in offers),
                            "each sensor must send ten 48-byte datagrams")
                    received = result.scalar("buoy.app[0]", "packetReceived:count")
                    require(0 <= received <= size * 10, "invalid number of deliveries")
                    outcomes[mac] = (offers, received / (size * 10))
                require(outcomes["Aloha"][0] == outcomes["Csma"][0], f"different offers in pair {size}/{seed}")
                pairs.append(dict(seed=seed, aloha=outcomes["Aloha"][1], csma=outcomes["Csma"][1]))
                if precision is not None and len(pairs) >= minimum_pairs:
                    estimate = sequential_interval([p["csma"] - p["aloha"] for p in pairs],
                                                   minimum_pairs, repetitions, groups=len(sizes))
                    if estimate["half_width"] <= precision:
                        break
            entry = dict(sensors=size, delivery_fractions=pairs)
            if precision is None:
                entry["csma_minus_aloha"] = interval([p["csma"] - p["aloha"] for p in pairs])
            else:
                entry["sequential_interval"] = estimate
                entry["precision_reached"] = estimate["half_width"] <= precision
            summary.append(entry)
        (self.output / "paired.json").write_text(json.dumps(summary, indent=2))

    def scale(self, sizes):
        for size in sizes:
            result = self.run(ROOT / "showcases/ais/trafficdensity", "Fleet",
                              f"vessels-{size}", ["-f", "omnetpp.ini", "-f", str(HERE / "fleet.ini"), f"--*.fleetSize={size}"],
                              measure=True)
            require(("scalar", f"ship[{size}].radio.transmitter", "rfTransmissions:count") not in result.data,
                    "unexpected fleet size")
            count = sum(result.scalar(f"ship[{i}].radio.transmitter", "rfTransmissions:count")
                        for i in range(size))
            require(count > 0, "fleet emitted no AIS bursts")
            schedule = subprocess.check_output([sys.executable, "generate_leo_pass.py", "--num-sats",
                                                str(size), "--duration-s", "240"], cwd=CONSTELLATION, text=True)
            ini = self.output / f"satellites-{size}.ini"
            ini.write_text("[Config Scale]\nextends = ConstellationHandover\n" + schedule)
            result = self.run(CONSTELLATION, "Scale", f"satellites-{size}",
                              ["-f", "omnetpp.ini", "-f", str(ini)], measure=True)
            require(("scalar", f"sat[{size}].satMac", "satelliteHandovers:last") not in result.data,
                    "unexpected constellation size")
            for i in range(size):
                result.check(f"sat[{i}].satMac", "satelliteHandovers:last", 0)
            require(result.scalar("ship[0].satMac", "satelliteHandovers:last") > 0,
                    "no satellite acquired")


def interval(differences):
    from scipy.stats import t
    require(len(differences) >= 2 and all(map(math.isfinite, differences)), "need at least two finite pairs")
    mean = statistics.mean(differences)
    half_width = t.ppf(0.975, len(differences) - 1) * statistics.stdev(differences) / math.sqrt(len(differences))
    return dict(pairs=len(differences), mean=mean, lower_95=mean - half_width, upper_95=mean + half_width)


def load_study_bundle(root, name, groups, mode):
    """Read either the original reference mapping or an integrated summary."""
    env = json.loads((root / "environment.json").read_text())
    if "study_paths" in env:
        require(name in env["study_paths"], f"{root}: missing study {name}")
        paths = env["study_paths"][name]
        # The original capture predates campaign-level provenance.
        original = "tracked_input_hashes" in env
    else:
        studies = json.loads((root / "studies.json").read_text())
        require(name in studies, f"{root}: missing study {name}")
        status = studies[name]
        require(status["status"] == "passed", f"{root}: incomplete checker {name}")
        paths = status["campaigns"]
        original = False
    runs, inputs, environments = {}, {}, []
    campaigns, directories = [], []
    for relative in paths:
        directory = (root / relative).resolve()
        require(directory.is_relative_to(root.resolve()), f"Invalid study path {relative}")
        rows = validate_campaign(directory, None if original else mode)
        campaigns.append(rows)
        directories.append(directory)
        if original:
            campaign_env = dict(env, binary_sha256=env["files"]["src/libARDORA.so"],
                                feature_state_sha256=env["files"][".oppfeaturestate"])
            inputs.update(env["tracked_input_hashes"])
        else:
            campaign_env = json.loads((directory / "environment.json").read_text())
            inputs.update(campaign_env["inputs"])
            if (root / "studies.json").exists():
                require(env["revision"] == campaign_env["revision"] and env["mode"] == campaign_env["mode"]
                        and env["sha256"] == campaign_env["binary_sha256"]
                        and env.get("inet_sha256") == campaign_env.get("inet_binary_sha256"),
                        f"{directory}: suite and campaign build metadata differ")
        environments.append(campaign_env)
        for row in rows:
            key = run_key(row)
            require(key not in runs, f"Duplicate study run {key}")
            require("--" + mode in row["command"], f"Wrong launcher mode for {key}")
            runs[key] = directory / row["directory"]
    validate_study_groups(groups, campaigns)
    for other in environments[1:]:
        validate_context(environments[0], other, "standalone")
    return directories, runs, inputs, environments[0]


def validate_navigation_replay(folder, inputs, env):
    """Keep the saved route and numerical environment compatible with replay."""
    route = f"showcases/{folder}/fusion-route.txt"
    validate_inputs(inputs, {route: digest(ROOT / route)}, [route])
    packages = env["packages"]
    numpy_version = (packages.get("numpy") if isinstance(packages, dict) else
                     next((p.split("==", 1)[1] for p in packages if p.lower().startswith("numpy==")), None))
    require(numpy_version == package_metadata.version("numpy"), "Incompatible NumPy replay version")


def compare_studies(args):
    require(not sys.flags.optimize and not os.environ.get("PYTHONOPTIMIZE"), "Study checkers require Python assertions")
    left, right = args.reference.resolve(), args.candidate.resolve()
    require(left != right, "Distinct evidence bundles required")
    for root in (left, right):
        manifest = root / "sha256.json"
        if manifest.exists():
            for relative, expected in json.loads(manifest.read_text()).items():
                path = (root / relative).resolve()
                require(path.is_relative_to(root) and path.is_file() and digest(path) == expected,
                        f"{root}: missing or changed artifact {relative}")
    names = {name for suite in STUDIES.values() for name, *_ in suite}
    if args.kind == "standalone":
        names = {"adaptive-fusion", "fleet", "adaptive-dock"}
    for root in (left, right):
        manifest = root / "studies.json"
        if manifest.exists():
            complete = {name for name, row in json.loads(manifest.read_text()).items() if row["status"] == "passed"}
        else:
            complete = set(json.loads((root / "environment.json").read_text())["study_paths"])
        require(names <= complete, f"{root}: incomplete studies {sorted(names - complete)}")
    total, series_count = 0, 0
    for suite, entries in STUDIES.items():
        for name, folder, groups, checker, options in entries:
            if name not in names:
                continue
            a_paths, a, a_inputs, a_env = load_study_bundle(left, name, groups, "release")
            b_paths, b, b_inputs, b_env = load_study_bundle(right, name, groups,
                                                            "debug" if args.kind == "modes" else "release")
            validate_context(a_env, b_env, args.kind)
            require(a.keys() == b.keys(), f"{name}: mismatched study membership")
            # Compare scenario inputs and the route required by the fusion
            # checker. Checker code itself can be improved between revisions.
            prefix = f"showcases/{folder}/"
            inputs = {path for path in a_inputs.keys() | b_inputs.keys() if path.startswith(prefix)
                      and Path(path).suffix in {".ini", ".ned", ".xml", ".txt", ".csv", ".json"}}
            validate_inputs(a_inputs, b_inputs, inputs)
            if suite == "navigation":
                validate_navigation_replay(folder, a_inputs, a_env)
                validate_navigation_replay(folder, b_inputs, b_env)
            scripts = sorted((ROOT / "showcases" / folder).glob("check*.py"))
            print(f"{name}: replay checker hashes {json.dumps({p.name: digest(p) for p in scripts})}", flush=True)
            for key, directory in a.items():
                validate_workload(result_metadata(directory), result_metadata(b[key]))
                series_count += compare_observations(directory, b[key])
            command = [sys.executable, str(ROOT / "showcases" / folder / checker), *options]
            if suite == "navigation":
                subprocess.run(command + [str(a_paths[0]), "--compare", str(b_paths[0])], check=True)
            else:
                for paths in (a_paths, b_paths):
                    subprocess.run(command + list(map(str, paths)), check=True)
            total += len(a)
            print(f"{name}: {len(a)} matched runs, all recorded scalar and vector series compared", flush=True)
    print(f"{args.kind}: {total} matched runs, {series_count} vector series; "
          "cross-vector event order checked for navigation requests and radio transmission starts")


def parse_suites(parser, argv):
    parser.add_argument("suites", nargs="+", choices=["all", "select", "resilience", "ocean", "coastal", "observatoryiii", "observatoryiv", "observatoryv", "observatoryvi", "observatoryvii", "observatoryviii", *SUITES, *STUDIES])
    parser.add_argument("--batch", action="store_true", help="use CI fixture optimizations and finish all native checks")
    parser.add_argument("--reuse-vdes-probes", action="store_true",
                        help="reuse identical VDES probes within an immutable native batch")
    parser.add_argument("--shard", type=int, choices=(1, 2), help="run one of two disjoint native batches")
    parser.add_argument("--longest-first", type=Path, metavar="DURATIONS.jsonl",
                        help="start each batch with unmeasured fixtures, then the rest from longest to shortest")
    add_jobs(parser)
    parser.add_argument("--mode", choices=["debug", "release"],
                        help="defaults to debug for suites including native tests, otherwise release")
    parser.add_argument("--output", type=Path, help="new directory, defaults to a fresh temporary directory")
    parser.add_argument("--sizes", type=int, nargs="+", default=[4, 8, 16],
                        help="distinct populations (scale 1–255, benchmark or both 2–128)")
    parser.add_argument("--pairs", type=int, default=5)
    parser.add_argument("--precision", type=float, help="stop paired benchmark when simultaneous half-width is at most this fraction")
    parser.add_argument("--minimum-pairs", type=int, default=5)
    args = parser.parse_args(argv)
    if args.precision is not None and (not 0 < args.precision <= 1 or not 2 <= args.minimum_pairs <= args.pairs):
        parser.error("precision must lie in (0,1] and minimum-pairs in [2,pairs]")
    if args.pairs < 2:
        parser.error("choose at least 2 pairs")
    if (len(set(args.suites)) != len(args.suites) or ("all" in args.suites and len(args.suites) > 1)
            or set(args.suites) >= {"coastal", "observatoryiii"} or set(args.suites) >= {"native", "select"}):
        parser.error("choose distinct suites, use all alone and select separately from native")
    suites = SUITES if args.suites == ["all"] else args.suites
    if len(set(args.sizes)) != len(args.sizes):
        parser.error("choose distinct population sizes")
    if "benchmark" in suites and any(not 2 <= size <= 128 for size in args.sizes):
        parser.error("benchmark requires 2–128 sensors per size (128 dedicated random streams)")
    if "scale" in suites and any(not 1 <= size <= 255 for size in args.sizes):
        parser.error("scale requires 1–255 vessels and satellites per size (one-byte satellite IDs)")
    if args.batch and "native" not in suites:
        parser.error("--batch requires the native suite")
    if args.reuse_vdes_probes and not args.batch:
        parser.error("--reuse-vdes-probes requires --batch")
    if args.shard is not None and not args.batch:
        parser.error("--shard requires --batch")
    if args.longest_first is not None:
        if not args.batch:
            parser.error("--longest-first requires --batch")
        if not args.longest_first.is_file():
            parser.error("--longest-first requires an existing timing file")
        args.longest_first = args.longest_first.resolve()
    if args.mode is None:
        args.mode = "debug" if "native" in suites else "release"
    args.suites = suites
    return args


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "compare":
        parser = argparse.ArgumentParser(description="Compare saved maritime study evidence")
        parser.add_argument("--kind", choices=("parent", "standalone", "modes"), required=True)
        parser.add_argument("reference", type=Path)
        parser.add_argument("candidate", type=Path)
        compare_studies(parser.parse_args(sys.argv[2:]))
        return
    parser = argparse.ArgumentParser(description=__doc__)
    args = parse_suites(parser, sys.argv[1:])
    if Path(os.environ.get("ARDORA_ROOT", "")).resolve() != ROOT or not os.environ.get("ARDORA_ROOT"):
        parser.error("run 'source ./setenv' in the ARDORA root")
    if args.output:
        args.output.mkdir(parents=True)
    output = args.output.resolve() if args.output else Path(tempfile.mkdtemp(prefix="inet-maritime-"))
    print(f"Outputs in {output}", flush=True)
    os.environ.setdefault("MPLCONFIGDIR", str(output / "matplotlib"))
    library = ROOT / "src" / ("libARDORA_dbg.so" if args.mode == "debug" else "libARDORA.so")
    revision, status = source_state(ROOT)
    metadata = dict(argv=sys.argv, revision=revision, status=status,
                    library=str(library), mode=args.mode, jobs=args.jobs)
    metadata["sha256"] = digest(library)
    inet_library = Path(os.environ["INET_ROOT"]) / "src" / library.name.replace("ARDORA", "INET")
    metadata.update(inet_library=str(inet_library), inet_sha256=digest(inet_library))
    (output / "environment.json").write_text(json.dumps(metadata, indent=2))
    suite = Suite(output, args.mode, args.jobs)
    for kind in args.suites:
        if kind in ("native", "select"):
            suite.native(kind == "select", args.batch, args.longest_first, args.shard, args.reuse_vdes_probes)
        elif kind in ("python", "live"):
            suite.python(kind == "live")
        elif kind == "benchmark":
            suite.benchmark(args.pairs, args.sizes, args.precision, args.minimum_pairs)
        elif kind == "scale":
            suite.scale(args.sizes)
        elif kind in STUDIES:
            suite.run_studies(kind)
        else:
            getattr(suite, kind)()
        print(f"{kind} completed", flush=True)


if __name__ == "__main__":
    main()
