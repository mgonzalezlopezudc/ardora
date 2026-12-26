import json
from pathlib import Path
import unittest

from mission_control import simulate


class MissionControlTest(unittest.TestCase):
    def setUp(self):
        self.scenario = json.loads(Path(__file__).with_name("collection.json").read_text())

    def test_interruption_reassignment_and_commands(self):
        events = json.loads(Path(__file__).with_name("mission_events.json").read_text())
        result = simulate(self.scenario, events)
        kinds = [entry["event"] for entry in result["events"]]
        self.assertIn("interrupted", kinds)
        self.assertIn("acknowledged", kinds)
        self.assertIn("duplicate", kinds)
        self.assertIn("expired", kinds)
        collected = [e["job"] for e in result["events"] if e["event"] == "collected"]
        self.assertEqual(sorted(collected), ["eastSensor", "sensor"])
        self.assertEqual(result["pending"], [])

    def test_recharge_and_reservation_after_collection(self):
        scenario = dict(power_w=1, load_w=0, charge_w=1,
                        mules=[dict(id="robot", depot=[0, 0], speed=1, energy=2, capacity=10)],
                        jobs=[dict(id="near", position=[1, 0], release=0, deadline=10),
                              dict(id="far", position=[2, 0], release=0, deadline=30)])
        result = simulate(scenario, [dict(type="replan", time=t) for t in (0, 1, 2, 11, 12, 16)])
        self.assertEqual([(e["job"], e["start"]) for e in result["events"] if e["event"] == "assigned"],
                         [("near", 0), ("far", 12)])
        self.assertEqual(result["pending"], [])
        with self.assertRaisesRegex(ValueError, "healthy"):
            simulate(scenario, [dict(type="replan", time=0), dict(type="repair", time=1, mule="robot")])
        interrupted = simulate(scenario, [dict(type="replan", time=0),
                                          dict(type="failure", time=2, mule="robot"),
                                          dict(type="repair", time=12, mule="robot")])
        self.assertEqual(interrupted["pending"], ["far"])

    def test_heartbeat_check_does_not_revive_a_failed_mule(self):
        events = [dict(type="failure", mule="dataMule", time=0),
                  dict(type="heartbeatCheck", mule="dataMule", time=10, timeout=1)]
        self.assertEqual(simulate(self.scenario, events)["events"][-1]["event"], "disabled")

    def test_deadline_before_release(self):
        self.scenario["jobs"][0]["release"] = 5
        command = dict(time=1, type="command", id="x", expires=3, job="sensor", deadline=2)
        self.assertEqual(simulate(self.scenario, [command])["events"][0]["event"], "refused")

    def test_missing_vehicle_fails(self):
        with self.assertRaisesRegex(ValueError, "unknown mule"):
            simulate(self.scenario, [{"time": 0, "type": "failure", "mule": "missing"}])

    def test_heartbeat_timeout_interrupts_the_active_job(self):
        events = [{"time": 0, "type": "replan"},
                  {"time": 1, "type": "heartbeat", "mule": "dataMule"},
                  {"time": 2, "type": "heartbeatCheck", "mule": "dataMule", "timeout": 2},
                  {"time": 3, "type": "heartbeatCheck", "mule": "dataMule", "timeout": 2},
                  {"time": 25, "type": "repair", "mule": "dataMule"},
                  {"time": 40, "type": "replan"}]
        result = simulate(self.scenario, events)
        self.assertIn({"time": 3, "event": "heartbeatLost", "mule": "dataMule"}, result["events"])
        self.assertIn({"time": 3, "event": "interrupted", "job": "sensor", "mule": "dataMule"}, result["events"])
        self.assertNotIn("dataMule", result["disabled"])

    def test_expired_command_cannot_change_deadline(self):
        result = simulate(self.scenario, [{"time": 1, "type": "command", "id": "x",
                                          "expires": 1, "job": "sensor", "deadline": 100},
                                          {"time": 9, "type": "replan"}])
        self.assertEqual([e["event"] for e in result["events"]], ["expired"])


if __name__ == "__main__":
    unittest.main()
