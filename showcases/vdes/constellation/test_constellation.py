"""Exercise the showcase configurations with an already built release library."""

from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


class ConstellationIntegrationTest(unittest.TestCase):
    def samples(self, vectors, module, name):
        match = re.search(rf"^vector (\d+) VdesConstellationDtn\.{re.escape(module)} {name}:vector ETV$",
                          vectors, re.M)
        self.assertIsNotNone(match, (module, name))
        return [(float(time), float(value)) for time, value in
                re.findall(rf"^{match.group(1)}\s+\d+\s+(\S+)\s+(\S+)$", vectors, re.M)]

    def test_adjacent_minute_bulletins(self):
        if not shutil.which("ardora") or not (ROOT / "src/libARDORA.so").exists():
            self.skipTest("activate ARDORA and build the release library")
        schedule = subprocess.check_output(
            [sys.executable, "generate_leo_pass.py", "--num-sats", "128", "--duration-s", "240"],
            cwd=HERE, text=True)
        with tempfile.TemporaryDirectory() as output:
            config = Path(output) / "scale.ini"
            config.write_text("[Config Scale]\nextends = ConstellationHandover\n" + schedule)
            subprocess.run(["ardora", "--release", "-u", "Cmdenv", "-c", "Scale", "-r", "0", "--seed-set=0",
                            f"--result-dir={output}", "-f", "omnetpp.ini", "-f", str(config)],
                           cwd=HERE, check=True, stdout=subprocess.DEVNULL)
            vectors = next(Path(output).glob("*.vec")).read_text()

        # Slot zero would require a transmission before simulation start.
        # Each later minute has a different satellite and six fragments.
        for ship in range(2):
            active = self.samples(vectors, f"ship[{ship}].satMac", "activeSatelliteId")
            self.assertEqual([identifier for _, identifier in active], [127, 0, 126, 0, 124, 0])
            for minute, ((acquired, _), (expired, _)) in enumerate(zip(active[::2], active[1::2]), 1):
                self.assertLess(minute * 60 + 2, acquired)
                self.assertLess(acquired, minute * 60 + 3)
                self.assertEqual(expired, (minute + 1) * 60)

    def check_two_pass_delivery(self, result_dir, scalar, expected):
        self.assertEqual(scalar("ship[0].satMac", "satelliteHandovers:last"), 2)
        self.assertEqual(scalar("gateway.app[0]", "satSuccess"), 2)
        self.assertEqual(scalar("sat[1].satApp", "groundHandoffs"), 1)
        for index in range(2):
            self.assertEqual(scalar(f"groundIngress.app[{index}]", "submitted"), 1)
        self.assertEqual(scalar("groundRelay.agent", "udpSubmitted"), expected)
        self.assertEqual(scalar("shore.app[1]", "duplicates"), 0)

        # Verify the serving satellite sequence and the contact used by each delivery.
        vectors = next(result_dir.glob("*.vec")).read_text()

        active = self.samples(vectors, "ship[0].satMac", "activeSatelliteId")
        self.assertEqual([identifier for _, identifier in active if identifier], [1, 2])
        for instant, satellite in ((64, 1), (150, 0), (184, 2)):
            current = next((identifier for time, identifier in reversed(active) if time <= instant), None)
            self.assertEqual(current, satellite, f"Satellite at {instant} s")
        deliveries = self.samples(vectors, "shore.app[1]", "observationDelay")
        self.assertEqual(len(deliveries), expected)
        for (arrival, delay), (generated, start, end) in zip(deliveries, [(64, 110, 160), (184, 230, 240)]):
            self.assertAlmostEqual(arrival - delay, generated)
            self.assertLessEqual(start, arrival)
            self.assertLess(arrival, end)

    def test_delivery_controls_and_visualizer_parity(self):
        runner = shutil.which("ardora")
        library = ROOT / "src/libARDORA.so"
        if not runner or not library.exists():
            self.skipTest("activate OMNeT++ and INET, build ARDORA release and put ardora on PATH")

        def run_case(config, result_dir, ini="omnetpp.ini"):
            subprocess.run([runner, "-u", "Cmdenv", "-c", config, f"--result-dir={result_dir}", str(ini)],
                           cwd=HERE, check=True, stdout=subprocess.DEVNULL)
            scalars = next(result_dir.glob("*.sca")).read_text()

            def scalar(module, name):
                pattern = rf"^scalar VdesConstellationDtn\.{re.escape(module)} {re.escape(name)} (\d+)$"
                values = re.findall(pattern, scalars, re.M)
                self.assertEqual(len(values), 1, (module, name))
                return int(values[0])

            return scalar

        cases = {
            # Number of observations generated and number expected at shore.
            "ConstellationObservation": (1, 1),
            "ConstellationObservation3d": (1, 1),
            "ConstellationObservationMissedContact": (1, 0),
            "ConstellationObservationExpired": (1, 0),
            "ConstellationTwoPassDelivery": (2, 2),
            "ConstellationTwoPassMissedContact": (2, 1),
        }
        with tempfile.TemporaryDirectory() as output:
            for config, (generated, expected) in cases.items():
                with self.subTest(config=config):
                    result_dir = Path(output) / config
                    scalar = run_case(config, result_dir)
                    self.assertEqual(scalar("source.app[0]", "generated"), generated)
                    self.assertEqual(scalar("sat[0].satApp", "groundHandoffs"), 1)
                    self.assertEqual(scalar("groundRelay.app[1]", "dtnAdmitted"), generated)
                    self.assertEqual(scalar("shore.app[1]", "unique"), expected)
                    if generated == 2:
                        self.check_two_pass_delivery(result_dir, scalar, expected)
                    if not expected:
                        self.assertEqual(scalar("groundRelay.agent", "expired"), 1)

            for config in ("ConstellationHandover", "Constellation3d"):
                with self.subTest(config=config):
                    scalar = run_case(config, Path(output) / config)
                    for ship in range(2):
                        self.assertEqual(scalar(f"ship[{ship}].satMac", "satelliteHandovers:last"), 2)

            for empty, expected in ((False, 1), (True, 0)):
                with self.subTest(generated_empty_contact=empty):
                    args = [sys.executable, str(HERE / "generate_leo_pass.py"),
                            "--num-sats", "4", "--duration-s", "3600"]
                    if empty:
                        args += ["--ground-contacts", ""]
                    generated = subprocess.check_output(args, text=True)
                    config = Path(output) / ("empty.ini" if empty else "passes.ini")
                    config.write_text(f'include {HERE / "omnetpp.ini"}\n\n'
                                      '[Config GeneratedPasses]\nextends = ConstellationObservation\n' + generated)
                    scalar = run_case("GeneratedPasses", Path(output) / config.stem, config)
                    self.assertEqual(scalar("sat[0].satApp", "groundHandoffs"), 1)
                    self.assertEqual(scalar("groundRelay.app[1]", "dtnAdmitted"), 1)
                    self.assertEqual(scalar("shore.app[1]", "unique"), expected)

            generated = subprocess.check_output(
                [sys.executable, str(HERE / "generate_leo_pass.py"), "--num-sats", "4",
                 "--duration-s", "3600", "--lat-deg", "90", "--inclination-deg", "0"], text=True)
            self.assertIn('*.groundRelay.app[0].contacts = ""', generated)
            config = Path(output) / "no-passes.ini"
            config.write_text(f'include {HERE / "omnetpp.ini"}\n\n'
                              '[Config GeneratedPasses]\nextends = ConstellationObservation\n' + generated)
            scalar = run_case("GeneratedPasses", Path(output) / config.stem, config)
            self.assertEqual(scalar("sat[0].satApp", "groundHandoffs"), 0)
            self.assertEqual(scalar("shore.app[1]", "unique"), 0)


if __name__ == "__main__":
    unittest.main()
