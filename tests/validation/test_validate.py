import unittest

from validate import evaluate


def attributes(config, seed):
    return [dict(type="runattr", attrname=key, attrvalue=value, run="trial")
            for key, value in (("configname", config), ("runnumber", "0"), ("seedset", seed))]


class ReceiverValidation(unittest.TestCase):
    def test_interval_and_denominator(self):
        rows = attributes("SyntheticPer01", "42")
        for name, value in (("attempts", 10000), ("outside table range", 0), ("failures", 913)):
            rows.append(dict(type="scalar", run="trial", module="AcousticPerValidation.receiver.receiver",
                             name="PER " + name, value=str(value)))
        for failures, expected in ((912, False), (913, True), (1089, True), (1090, False)):
            rows[-1]["value"] = str(failures)
            self.assertEqual(evaluate("SyntheticPer01", rows)["passed"], expected)
        rows[-1]["value"] = "1022"
        rows[-3]["value"] = "9999"
        self.assertFalse(evaluate("SyntheticPer01", rows)["passed"])
        rows[-3]["module"] = "AcousticPerValidation.source.receiver"
        with self.assertRaises(ValueError):
            evaluate("SyntheticPer01", rows)

    def test_power(self):
        rows = attributes("FreeSpace", "0")
        sample = dict(type="vector", run="trial", module="MaritimePropagation.receiver",
                      name="desiredSignalPower:vector", vectime="1.1 2.1", vecvalue="2.16817e-8 2.16817e-8")
        self.assertTrue(evaluate("FreeSpace", rows + [sample])["passed"])
        self.assertFalse(evaluate("FreeSpace", rows + [dict(sample, vecvalue="2.16817e-8 1e-8")])["passed"])
        for invalid in ([], [sample, sample], [dict(sample, vecvalue="nan 1")],
                        [dict(sample, run="other")], [dict(sample, vectime="2 2")]):
            with self.assertRaises(ValueError):
                evaluate("FreeSpace", rows + invalid)
        with self.assertRaises(ValueError):
            evaluate("FreeSpace", attributes("FreeSpace", "42") + [sample])


if __name__ == "__main__":
    unittest.main()
