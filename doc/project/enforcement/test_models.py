from unittest import TestCase

from models import source_problems
from fixtures import classify


class ModelChecks(TestCase):
    def test_literal_names(self):
        names = {"par": {"speed"}, "registerSignal": {"arrival"}}
        source = 'par("speed"); registerSignal("arrival"); // par("bad")\npar("sped"); registerSignal("arival");'
        errors = list(source_problems(source, names))
        self.assertEqual(len(errors), 2)
        self.assertIn("sped", errors[0][1])
        self.assertIn("arival", errors[1][1])

    def test_clocks(self):
        ignored = '/* time(0) */ clock.time(); R"(std::rand())"; // std::random_device'
        self.assertFalse(list(source_problems(ignored, {})))
        calls = 'std::chrono::steady_clock::now(); rand(); std::random_device device;'
        self.assertEqual(len(list(source_problems(calls, {}))), 3)

    def test_success_banner(self):
        self.assertEqual(classify("ASSERT(valid);\n%contains: stdout\nOK"), (1, 0, "stdout"))
        self.assertEqual(classify('throw cRuntimeError("error");\n%contains: output.sca\n'), (0, 1, "exception+file"))

    def test_release_checks(self):
        self.assertEqual(classify("AIS_CHECK(valid);"), (0, 1, "exception"))
        self.assertEqual(classify("JANUS_CHECK(valid);"), (0, 1, "exception"))
