from unittest import TestCase

from models import source_problems
from fixtures import check_assertions, check_fixture, classify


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

    def test_ineffective_checks(self):
        for section, source in [("activity:", "ASSERT((true));"),
                                ("activity:", "int low=1'000; ASSERT(true); int high=2'000;"),
                                ("global:", "PROTOCOL_CHECK(1);"),
                                ("module: Observer", "ASSERT(++count == vec.size());"),
                                ("file: test.cc", 'ASSERT2(n-- == 2, "wrong count");'),
                                ("file: data.h", 'ASSERT2(true, "ok");')]:
            with self.subTest(source=source), self.assertRaisesRegex(ValueError, "case.test:2:"):
                check_fixture("case.test", f"%{section}\n{source}")

    def test_helper_assertion(self):
        with self.assertRaisesRegex(ValueError, "helper.h:1: unconditional success"):
            check_assertions("helper.h", "ASM_CHECK(true);")

    def test_quoted_checks(self):
        check_assertions("helper.h", 'ASSERT2((log(), valid), "message, details");')
        check_fixture("case.test", '%description:\nASSERT(true);\n%activity:\n'
                         '/* ASSERT(true); */ EV << "AIS_CHECK(1);"; ASSERT(count == 2);\n'
                         '%contains: stdout\nASSERT(true);\n%file: trace.txt\nASSERT(true);')

    def test_release_checks(self):
        self.assertEqual(classify("AIS_CHECK(valid);"), (0, 1, "exception"))
        self.assertEqual(classify("JANUS_CHECK(valid);"), (0, 1, "exception"))
