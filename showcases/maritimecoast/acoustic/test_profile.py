"""Offline checks for profile integration and independent radio clocks."""
import math
from pathlib import Path
import runpy
import unittest


# The adjacent field comparison also has a module named compare.
profile = runpy.run_path(str(Path(__file__).with_name("compare.py")))
CAST = b"""000 SVPT 0 0 000000 00001 SVPMON 000000 00003 10.0 0.0
3 1500
5 1500 0 0
10 1600
"""
VECTORS = """vector 20 AcousticComparison.source transmissionState:vector ETV
vector 30 AcousticComparison.receiver receptionState:vector ETV
20 0 0 1
20 2 4.0 2
20 4 5.1 1
30 0 0 1
30 3 4.012 3
30 5 5.112 1
""".splitlines()


class TestProfile(unittest.TestCase):
    def test_irregular_spacing_and_nonzero_start(self):
        samples = profile["read_cast"](CAST)
        expected = 2 / 1500 + math.log(1600 / 1500) / 20
        self.assertAlmostEqual(profile["profile_seconds"](samples), expected, places=15)

    def test_interior_sample_changes_reference(self):
        samples = [(2, 1500), (3, 1400), (4, 1500)]
        self.assertGreater(profile["profile_seconds"](samples), 2 / 1500)

    def test_invalid_cast(self):
        for old, new in [(b"00003", b"00002"), (b"10.0", b"11.0"), (b"SVPT", b"other"),
                         (b"5 1500", b"3 1500"), (b"5 1500", b"2 1500"),
                         (b"5 1500", b"nan 1500"), (b"5 1500", b"5 0"),
                         (b"5 1500", b"5 inf")]:
            with self.subTest(new=new), self.assertRaises(ValueError):
                profile["read_cast"](CAST.replace(old, new))

    def test_unpinned_input_rejected_before_launch(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            profile["compare"](CAST, "release", None)

    def test_radio_start_times(self):
        self.assertAlmostEqual(profile["observed_seconds"](VECTORS), 0.012)

    def test_ambiguous_or_impossible_arrival(self):
        for lines in (VECTORS[:-2], VECTORS + ["30 9 6.0 3"], VECTORS[:-2] + ["30 3 3.9 3"]):
            with self.subTest(lines=lines), self.assertRaises(ValueError):
                profile["observed_seconds"](lines)


if __name__ == "__main__":
    unittest.main()
