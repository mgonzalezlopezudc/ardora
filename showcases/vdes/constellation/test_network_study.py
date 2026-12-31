# SPDX-License-Identifier: LGPL-3.0-or-later
import copy
import json
from pathlib import Path
import unittest
from unittest.mock import patch

from network_study import _IndexedLink, available, earth_clear, position, received_power_dbm, select_route, simulate, slot_contacts
from fleet_study import scenario


class NetworkStudyTest(unittest.TestCase):
    def setUp(self):
        self.config = json.loads(Path(__file__).with_name("network-study.json").read_text())

    def test_scheduled_paths_and_priorities(self):
        result = simulate(self.config)
        self.assertEqual(result["delivered"], {"ais": 1, "asm": 2, "wifi-data": 5, "cell-data": 5, "sat-record": 7})
        sends = [e for e in result["events"] if e["event"] == "transmitted"]
        self.assertEqual([e["technology"] for e in sends if e["packet"] == "sat-record"],
                         ["VDE-SAT", "inter-satellite", "satellite-ground", "broadband"])

    def test_missing_contact_and_terrain(self):
        self.config["links"][2]["windows"] = []
        self.config["links"][4]["terrain_loss_db"] = 200
        result = simulate(self.config)
        self.assertEqual(result["delivered"], {"wifi-data": 5, "cell-data": 5})
        self.assertEqual(result["discarded"], {"ais": "expired", "asm": "expired"})
        self.assertIn("sat-record", result["retained"])

    def test_shared_beam_and_overflow(self):
        self.config["nodes"]["vessel"]["queue_packets"] = 1
        result = simulate(self.config)
        self.assertEqual(result["discarded"]["ais"], "queue_full")
        self.assertEqual(result["discarded"]["asm"], "queue_full")
        transmissions = [e for e in result["events"] if e["event"] == "transmitted"]
        self.assertEqual(len([e for e in transmissions if e["time_s"] == 2]), 1)

    def test_expiry_releases_capacity_before_same_slot_arrivals(self):
        self.config["nodes"]["vessel"]["queue_packets"] = 1
        self.config["packets"] = self.config["packets"][1:3]
        self.config["packets"][0]["deadline_s"] = 1
        self.config["packets"][1]["created_s"] = 1
        self.config["links"][4]["windows"] = [[1, 2]]
        result = simulate(self.config)
        self.assertEqual(result["discarded"], {"ais": "expired"})
        self.assertEqual(result["delivered"], {"asm": 2})

    def test_sparse_expiry_before_arrival_and_window_opening(self):
        self.config["duration_s"] = 100
        for edge in self.config["links"]:
            edge["windows"] = []
        coast = self.config["links"][4]
        coast["windows"] = [[60, 62]]
        self.config["nodes"]["vessel"]["queue_packets"] = 1
        first, second = copy.deepcopy(self.config["packets"][1:3])
        first.update(created_s=0, deadline_s=60)
        second.update(created_s=60, deadline_s=80)
        self.config["packets"] = [first, second]
        with patch("network_study.position", wraps=position) as positions:
            result = simulate(self.config)
        self.assertEqual(result["discarded"], {first["id"]: "expired"})
        self.assertEqual(result["delivered"], {second["id"]: 61})
        at_opening = [e["event"] for e in result["events"] if e["time_s"] == 60]
        self.assertEqual(at_opening, ["route_selected", "expired", "queued", "transmitted"])
        self.assertLess(positions.call_count, 10 * len(self.config["nodes"]))

    def test_sparse_indexed_windows_and_invalid_alternative(self):
        self.config["duration_s"] = 100
        for edge in self.config["links"]:
            edge["windows"] = []
        coast = self.config["links"][4]
        coast["windows"] = [[t, t + 1] for t in range(60, 80, 2)]
        packet = copy.deepcopy(self.config["packets"][1])
        packet.update(deadline_s=100, routes=[["vessel", "shore"],
                                            ["vessel", "wifi", "shore"]])
        self.config["packets"] = [packet]
        edge = next(e for e in self.config["links"] if e["from"] == "vessel" and e["to"] == "wifi")
        edge["windows"] = [[70, 71]]
        edge["beam"] = dict(latitude_deg=0, longitude_deg=0, half_angle_deg=10,
                            interference_radius_deg=5, channel="A")
        with self.assertRaisesRegex(ValueError, "beam requires"):
            simulate(self.config)
        del edge["beam"]
        result = simulate(self.config)
        self.assertEqual(result["events"][0]["forecast_arrival_s"], 61)
        self.assertEqual(result["delivered"], {packet["id"]: 61})

    def test_forecast_reuses_contacts_without_reserving_slots(self):
        # Both packets see the same first window. Only one can use its first slot.
        self.config["packets"] = self.config["packets"][1:3]
        coast = self.config["links"][4]
        coast["windows"] = [[2, 4]]
        with patch("network_study.position", wraps=position) as positions, \
                patch("network_study.available", wraps=available) as contacts:
            result = simulate(self.config)
        forecasts = [e["forecast_arrival_s"] for e in result["events"] if e["event"] == "route_selected"]
        self.assertEqual(forecasts, [3, 3])
        self.assertEqual(result["delivered"], {"ais": 3, "asm": 4})
        self.assertEqual([call.args[2] for call in contacts.call_args_list], [0, 1, 2, 3])
        self.assertEqual(sum(call.args[1] == 2 for call in positions.call_args_list), len(self.config["nodes"]))

        coast["windows"] = []
        self.assertEqual(simulate(self.config)["delivered"], {})

    def test_loss_budget_and_bad_route(self):
        self.assertAlmostEqual(received_power_dbm(1000, 162e6, 30) -
                               received_power_dbm(1000, 162e6, 30, loss_db=20), 20)
        self.config["packets"][0]["route"] = ["vessel", "ground"]
        with self.assertRaisesRegex(ValueError, "matching link"):
            simulate(self.config)

    def test_invalid_budget_and_duplicate_resource(self):
        self.config["links"][0]["frequency_hz"] = float("nan")
        with self.assertRaisesRegex(ValueError, "link budget"):
            simulate(self.config)
        self.config["links"][0]["frequency_hz"] = 157e6
        self.config["links"][0]["resources"] = ["beam0", "beam0"]
        with self.assertRaisesRegex(ValueError, "repeats"):
            simulate(self.config)

    def test_intersatellite_earth_occlusion(self):
        self.assertTrue(earth_clear((7e6, 0, 0), (7e6, 1e5, 0)))
        self.assertFalse(earth_clear((7e6, 0, 0), (-7e6, 0, 0)))

    def test_forecast_chooses_alternate_when_coast_is_blocked(self):
        packet = {"id": "choice", "class": "observation", "created_s": 0, "deadline_s": 12,
                  "bytes": 64, "routes": [["vessel", "shore"], ["vessel", "wifi", "shore"]]}
        self.config["packets"] = [packet]
        result = simulate(self.config)
        self.assertEqual(result["delivered"]["choice"], 1)
        self.config["links"][4]["terrain_loss_db"] = 200
        result = simulate(self.config)
        self.assertEqual(result["delivered"]["choice"], 5)
        event = result["events"][0]
        self.assertEqual(event["route"], ["vessel", "wifi", "shore"])

    def test_route_ties_deadline_and_unusable_fallback(self):
        config = scenario(2, 1, 240)
        config["packets"] = config["packets"][:1]
        packet = config["packets"][0]
        # All routes have a permanently unavailable final link.
        for edge in config["links"]:
            if edge["to"] == "shore":
                edge["windows"] = []
        lookup = {(edge["from"], edge["to"]): edge for edge in config["links"]}
        with patch("network_study.slot_contacts", wraps=slot_contacts) as contacts:
            select_route(packet["routes"], packet, lookup, config["nodes"], 240, {})
            contacts.assert_not_called()
        result = simulate(config)
        event = result["events"][0]
        self.assertEqual((event["route"], event["forecast_arrival_s"]), (packet["routes"][0], None))

        packet["routes"] = [["ship0", "sat0", "ground0", "shore"]] * 2
        for edge in config["links"]:
            edge["windows"] = [[0, 240]]
        result = simulate(config)
        arrival = result["events"][0]["forecast_arrival_s"]
        self.assertIsNotNone(arrival)
        self.assertEqual(result["events"][0]["route"], packet["routes"][0])
        packet["deadline_s"] = arrival
        self.assertIsNone(simulate(config)["events"][0]["forecast_arrival_s"])

    def test_forecast_does_not_hide_invalid_geometry(self):
        # A winning first route must not hide an error reached by a later route.
        packet = {"id": "choice", "class": "observation", "created_s": 0,
                  "deadline_s": 12, "bytes": 64,
                  "routes": [["vessel", "shore"], ["vessel", "wifi", "shore"]]}
        self.config["packets"] = [packet]
        edge = next(e for e in self.config["links"] if e["from"] == "vessel" and e["to"] == "wifi")
        edge["windows"] = [[0, 12]]
        edge["beam"] = dict(latitude_deg=0, longitude_deg=0, half_angle_deg=10,
                            interference_radius_deg=5, channel="A")
        with self.assertRaisesRegex(ValueError, "beam requires"):
            simulate(self.config)

    def test_equal_forecasts_keep_first_distinct_route(self):
        routes = [["a", "b", "d"], ["a", "c", "d"]]
        lookup = {(a, b): {"windows": [[0, 10]], "bytes_per_slot": 64}
                  for route in routes for a, b in zip(route, route[1:])}
        packet = {"created_s": 0, "deadline_s": 10, "bytes": 64}
        with patch("network_study.slot_contacts", return_value=lambda a, b: True):
            self.assertEqual(select_route(routes, packet, lookup, {}, 10, {}), (2, routes[0]))
            self.assertEqual(select_route(routes[::-1], packet, lookup, {}, 10, {}), (2, routes[1]))

    def test_indexed_contact_windows_match_linear_boundaries(self):
        edge = self.config["links"][4].copy()
        edge["windows"] = [[10, 12], [2, 4], [4, 6], [3, 5], [16, 18],
                           [20, 21], [23, 24], [26, 27], [29, 30]]
        indexed = _IndexedLink(edge)
        nodes = self.config["nodes"]
        for time in range(32):
            positions = {name: position(node, time) for name, node in nodes.items()}
            self.assertEqual(available(edge, nodes, time, positions),
                             available(indexed, nodes, time, positions), time)
        self.assertEqual(edge["windows"][0], [10, 12])

    def test_failed_forecast_cache_respects_horizons_and_size(self):
        self.config["links"][4]["windows"] = []
        base = dict(id="0", **{"class": "AIS"}, created_s=0, deadline_s=8,
                    bytes=64, route=["vessel", "shore"])
        self.config["packets"] = [base, dict(base, id="1", created_s=1, deadline_s=7),
                                  dict(base, id="2", created_s=1, deadline_s=9),
                                  dict(base, id="3", created_s=1, deadline_s=7, bytes=65)]
        with patch("network_study.select_route", wraps=select_route) as forecasts:
            result = simulate(self.config)
        self.assertEqual(forecasts.call_count, 3)
        self.assertEqual([event["forecast_arrival_s"] for event in result["events"]
                          if event["event"] == "route_selected"], [None] * 4)

    def test_population_study(self):
        counts = {}
        for satellites in (2, 4):
            for stations in (1, 2):
                result = simulate(scenario(satellites, stations))
                self.assertEqual(result["offered"], 12)
                counts[satellites, stations] = len(result["delivered"])
        self.assertGreater(counts[4, 2], counts[2, 1])
        with self.assertRaises(ValueError):
            scenario(0, 1)

    def test_beam_footprint_and_same_channel_interference(self):
        beam = dict(latitude_deg=0, longitude_deg=0, half_angle_deg=10,
                    interference_radius_deg=5, channel="A")
        base = self.config["links"][2].copy()
        base.update(windows=[[0, 12]], resources=[], beam=beam, min_elevation_deg=-90)
        nodes = self.config["nodes"]
        nodes["ground2"] = dict(type="ground", latitude_deg=0, longitude_deg=1)
        pos = {name: position(node, 0) for name, node in nodes.items()}
        self.assertTrue(available(base, nodes, 0, pos))
        outside = dict(base, beam=dict(beam, longitude_deg=40))
        self.assertFalse(available(outside, nodes, 0, pos))
        second = dict(base, to="ground2", beam=dict(beam, longitude_deg=1))
        self.config["links"] = [base, second]
        self.config["packets"] = [
            dict(id="a", **{"class": "AIS"}, created_s=0, deadline_s=2, bytes=64, route=["sat1", "ground"]),
            dict(id="b", **{"class": "ASM"}, created_s=0, deadline_s=2, bytes=64, route=["sat1", "ground2"])]
        result = simulate(self.config)
        self.assertEqual(len([e for e in result["events"] if e["event"] == "interference"]), 4)
        self.assertEqual(result["delivered"], {})
        second["beam"] = dict(second["beam"], channel="B")
        self.assertEqual(len(simulate(self.config)["delivered"]), 2)


if __name__ == "__main__":
    unittest.main()
