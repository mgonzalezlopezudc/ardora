#!/usr/bin/env python3
"""Explore queued maritime traffic over sampled, shared contact resources."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
from bisect import bisect_right
from collections import defaultdict
from functools import cache
import json
import math
from pathlib import Path

from generate_leo_pass import RE_KM, elevation_deg, ground_ecef_m, sat_ecef_m


def received_power_dbm(distance_m, frequency_hz, power_dbm, gains_db=0, loss_db=0):
    """Free-space path loss with experiment-supplied gain and excess loss."""
    if distance_m <= 0 or frequency_hz <= 0:
        raise ValueError("distance and frequency must be positive")
    return power_dbm + gains_db - loss_db - 20 * math.log10(
        4 * math.pi * distance_m * frequency_hz / 299792458)


def distance(a, b):
    return math.dist(a, b)


def earth_clear(a, b):
    """Test whether a satellite-to-satellite segment clears the spherical Earth."""
    direction = [y - x for x, y in zip(a, b)]
    length_squared = sum(d * d for d in direction)
    if length_squared == 0:
        return False
    fraction = max(0, min(1, -sum(x * d for x, d in zip(a, direction)) / length_squared))
    closest = [x + fraction * d for x, d in zip(a, direction)]
    return math.hypot(*closest) > RE_KM * 1000


def position(node, time):
    if node["type"] == "satellite":
        return sat_ecef_m(time, node["altitude_km"], node["inclination_deg"],
                          node["raan_deg"], node["phase_deg"])
    return ground_ecef_m(node["latitude_deg"], node["longitude_deg"])


def angular_separation(a, b):
    denominator = math.hypot(*a) * math.hypot(*b)
    if not denominator:
        raise ValueError("zero-length direction")
    return math.degrees(math.acos(max(-1, min(1, sum(x*y for x, y in zip(a, b)) / denominator))))


class _IndexedLink(dict):
    """A simulation-local link with merged contact windows for binary search."""

    def __init__(self, link):
        super().__init__(link)
        self.starts, self.ends = [], []
        for start, end in sorted(link["windows"], key=lambda window: window[0]):
            if self.ends and start <= self.ends[-1]:
                self.ends[-1] = max(self.ends[-1], end)
            else:
                self.starts.append(start)
                self.ends.append(end)


def available(link, nodes, time, positions):
    """Return whether a configured contact and its instantaneous budget permit a transfer."""
    if isinstance(link, _IndexedLink):
        index = bisect_right(link.starts, time) - 1
        if index < 0 or time >= link.ends[index]:
            return False
    elif not any(start <= time < end for start, end in link["windows"]):
        return False
    src, dst = nodes[link["from"]], nodes[link["to"]]
    a, b = positions[link["from"]], positions[link["to"]]
    if src["type"] == dst["type"] == "satellite" and not earth_clear(a, b):
        return False
    if src["type"] == "satellite" and dst["type"] != "satellite":
        if elevation_deg(b, a) < link.get("min_elevation_deg", 0):
            return False
    if dst["type"] == "satellite" and src["type"] != "satellite":
        if elevation_deg(a, b) < link.get("min_elevation_deg", 0):
            return False
    beam = link.get("beam")
    if beam:
        if (src["type"] == "satellite") == (dst["type"] == "satellite"):
            raise ValueError("beam requires one satellite and one surface endpoint")
        satellite, ground = (a, b) if src["type"] == "satellite" else (b, a)
        center = ground_ecef_m(beam["latitude_deg"], beam["longitude_deg"])
        boresight = [x-y for x, y in zip(center, satellite)]
        direction = [x-y for x, y in zip(ground, satellite)]
        if angular_separation(boresight, direction) > beam["half_angle_deg"]:
            return False
    length = max(1.0, distance(a, b))
    if length > link.get("max_distance_m", float("inf")):
        return False
    # The sea contribution and terrain loss are declared link-budget inputs.
    gain = link.get("antenna_gain_db", 0) + link.get("sea_gain_db", 0)
    power = received_power_dbm(length, link["frequency_hz"], link["power_dbm"],
                               gain, link.get("terrain_loss_db", 0))
    return power >= link["sensitivity_dbm"]


def slot_contacts(nodes, lookup, time):
    """Share geometry and directed link budgets for one second of one scenario."""
    positions = {name: position(node, time) for name, node in nodes.items()}

    @cache
    def link_available(source, target):
        return available(lookup[source, target], nodes, time, positions)

    return link_available


def _next_window(link, time, end):
    """First configured open slot at or after time, bounded by end."""
    if isinstance(link, _IndexedLink):
        index = bisect_right(link.ends, time)
        return end if index == len(link.ends) else min(end, max(time, link.starts[index]))
    return min(end, min((max(time, start) for start, stop in link["windows"] if stop > time),
                        default=end))


def forecast(route, packet, lookup, nodes, duration, *, contacts=None):
    """Earliest arrival on an explicit route, ignoring contention and queueing."""
    if contacts is None:
        contacts = {}
    time = packet["created_s"]
    for source, target in zip(route, route[1:]):
        edge = lookup[source, target]
        if packet["bytes"] > edge["bytes_per_slot"]:
            return None
        limit = min(duration, packet["deadline_s"])
        while time < limit:
            if duration >= 60:
                time = _next_window(edge, time, limit)
                if time >= limit:
                    return None
            if time not in contacts:
                contacts[time] = slot_contacts(nodes, lookup, time)
            if contacts[time](source, target):
                time += 1
                break
            time += 1
        else:
            return None
    return time if time < packet["deadline_s"] and time < duration else None


def select_route(routes, packet, lookup, nodes, duration, contacts, *, exhaustive=False):
    """Advance competing routes one slot at a time, keeping input order for ties."""
    if len(routes) == 1 or exhaustive:
        forecasts = ((value, index, route) for index, route in enumerate(routes)
                     if (value := forecast(route, packet, lookup, nodes, duration, contacts=contacts)) is not None)
        arrival, _, route = min(forecasts, default=(None, None, routes[0]))
        return arrival, route

    limit = min(duration, packet["deadline_s"])
    # An empty window or insufficient capacity makes the entire route unusable.
    active = [(route, 0) for route in routes if all(
        lookup[a, b]["windows"] and packet["bytes"] <= lookup[a, b]["bytes_per_slot"]
        for a, b in zip(route, route[1:]))]
    for time in range(packet["created_s"], limit - 1):
        if not active:
            break
        if time not in contacts:
            contacts[time] = slot_contacts(nodes, lookup, time)
        following = []
        for route, hop in active:
            if time + len(route) - 1 - hop >= limit:
                continue
            if contacts[time](route[hop], route[hop + 1]):
                hop += 1
                if hop == len(route) - 1:
                    return time + 1, route
            following.append((route, hop))
        active = following
    return None, routes[0]


def simulate(config):
    """Forward whole packets in one-second slots over explicit routes.

    Events cover route choices, queue admissions, transfers, collisions and outcomes.
    A transfer reaches its next queue at the following second.
    """
    duration = config["duration_s"]
    if not isinstance(duration, int) or duration <= 0:
        raise ValueError("duration must be a positive whole number of seconds")
    nodes = config["nodes"]
    links = config["links"]
    if not nodes or any(n["type"] not in ("satellite", "surface", "ground") for n in nodes.values()):
        raise ValueError("invalid nodes")
    if any(not isinstance(n.get("queue_packets", 100), int) or n.get("queue_packets", 100) < 0
           for n in nodes.values()):
        raise ValueError("invalid queue capacity")
    if len({(e["from"], e["to"]) for e in links}) != len(links):
        raise ValueError("use distinct node pairs for parallel links")
    lookup = {(e["from"], e["to"]): e for e in links}
    capacities = config["resource_capacity"]
    if any(not isinstance(v, int) or v < 0 for v in capacities.values()):
        raise ValueError("invalid resource capacity")
    exhaustive = False
    for edge in links:
        if edge["from"] not in nodes or edge["to"] not in nodes or edge["from"] == edge["to"]:
            raise ValueError("invalid link endpoint")
        if not isinstance(edge["bytes_per_slot"], int) or edge["bytes_per_slot"] <= 0:
            raise ValueError("invalid link capacity")
        if any(resource not in capacities for resource in edge.get("resources", [])):
            raise ValueError("unknown resource")
        if len(set(edge.get("resources", []))) != len(edge.get("resources", [])):
            raise ValueError("link repeats a resource")
        for field in ("frequency_hz", "power_dbm", "sensitivity_dbm"):
            if not math.isfinite(edge[field]) or (field == "frequency_hz" and edge[field] <= 0):
                raise ValueError("invalid link budget")
        if any(not math.isfinite(edge.get(field, 0)) for field in
               ("antenna_gain_db", "sea_gain_db", "terrain_loss_db", "min_elevation_deg")):
            raise ValueError("invalid link budget")
        # Some errors are only raised when a link is actually in a window.
        # Evaluate all forecasts in these cases so an early winner cannot mask them.
        if not isinstance(edge.get("max_distance_m", 0), (float, int)):
            exhaustive = True
        if "beam" in edge:
            endpoints = (nodes[edge["from"]], nodes[edge["to"]])
            satellites = [node for node in endpoints if node["type"] == "satellite"]
            if len(satellites) != 1 or satellites[0]["altitude_km"] <= 0:
                exhaustive = True
            beam = edge["beam"]
            if not (-90 <= beam["latitude_deg"] <= 90 and -180 <= beam["longitude_deg"] <= 180 and
                    0 < beam["half_angle_deg"] <= 90 and 0 <= beam["interference_radius_deg"] <= 180 and
                    isinstance(beam["channel"], str) and beam["channel"]):
                raise ValueError("invalid beam geometry")
        if any(not (isinstance(start, int) and isinstance(end, int) and 0 <= start < end <= duration)
               for start, end in edge["windows"]):
            raise ValueError("invalid contact window")
    # Avoid indexing overhead for the short window lists common in small studies.
    lookup = {key: _IndexedLink(edge) if len(edge["windows"]) > 8 else edge
              for key, edge in lookup.items()}
    contacts = {}
    queues = {node: [] for node in nodes}
    arrivals = defaultdict(list)
    events = []
    offered = {}
    failed_forecasts = {}
    for original in config["packets"]:
        packet = dict(original)
        identity = packet["id"]
        routes = packet.get("routes", [packet.get("route", [])])
        if not isinstance(identity, str) or not identity or identity in offered or not routes or any(len(route) < 2 or
                any(n not in nodes for n in route) for route in routes):
            raise ValueError("invalid or duplicate packet identity or route")
        if any(route[0] != routes[0][0] or route[-1] != routes[0][-1] for route in routes):
            raise ValueError("alternative routes must share endpoints")
        if any((a, b) not in lookup for route in routes for a, b in zip(route, route[1:])):
            raise ValueError("packet route has no matching link")
        if not (isinstance(packet["created_s"], int) and 0 <= packet["created_s"] < duration and
                isinstance(packet["deadline_s"], int) and packet["created_s"] < packet["deadline_s"] and
                isinstance(packet["bytes"], int) and packet["bytes"] > 0):
            raise ValueError("invalid packet times or size")
        # A forecast permits waiting, so a failed horizon also covers any
        # later start and earlier deadline for the same routes and packet size.
        key = (tuple(map(tuple, routes)), packet["bytes"])
        failed = failed_forecasts.get(key)
        if (not exhaustive and failed is not None and failed[0] <= packet["created_s"]
                and packet["deadline_s"] <= failed[1]):
            arrival, packet["route"] = None, routes[0]
        else:
            arrival, packet["route"] = select_route(routes, packet, lookup, nodes, duration, contacts,
                                                     exhaustive=exhaustive)
            if arrival is None and not exhaustive:
                # Bound memory when a scenario contains many distinct route sets.
                if key not in failed_forecasts and len(failed_forecasts) >= 256:
                    del failed_forecasts[next(iter(failed_forecasts))]
                failed_forecasts[key] = (packet["created_s"], packet["deadline_s"])
        events.append(dict(time_s=packet["created_s"], packet=identity, event="route_selected",
                           route=packet["route"], forecast_arrival_s=arrival))
        offered[identity] = packet
        arrivals[packet["created_s"]].append((packet, 0))

    delivered, discarded = {}, {}
    # Keep the simple slot loop for short or continuously open studies.
    sparse = duration >= 60 and any(edge["windows"] != [[0, duration]] for edge in links)
    starts = sorted(arrivals, reverse=True) if sparse else []
    time = 0
    while time < duration:
        # Always evaluate the initial positions, even for an idle scenario.
        if time > 0 and time not in arrivals and not any(queues.values()):
            contacts.pop(time, None)
            time += 1
            continue
        for node, queue in queues.items():
            alive = []
            for packet, hop in queue:
                if time >= packet["deadline_s"]:
                    discarded[packet["id"]] = "expired"
                    events.append(dict(time_s=time, packet=packet["id"], event="expired", node=node))
                else:
                    alive.append((packet, hop))
            queues[node] = alive
        for packet, hop in arrivals[time]:
            identity, node = packet["id"], packet["route"][hop]
            if time >= packet["deadline_s"]:
                discarded[identity] = "expired"
                events.append(dict(time_s=time, packet=identity, event="expired", node=node))
            elif hop == len(packet["route"]) - 1:
                delivered[identity] = time
                events.append(dict(time_s=time, packet=identity, event="delivered", node=node))
            elif len(queues[node]) >= nodes[node].get("queue_packets", 100):
                discarded[identity] = "queue_full"
                events.append(dict(time_s=time, packet=identity, event="queue_full", node=node))
            else:
                queues[node].append((packet, hop))
                events.append(dict(time_s=time, packet=identity, event="queued", node=node))
        # No later transfer can use this slot. Only physical eligibility is
        # reusable, since contention and interference depend on the queues.
        link_available = contacts.pop(time, None) or slot_contacts(nodes, lookup, time)
        remaining = dict(capacities)
        used_links = set()
        candidates = []
        for node, queue in queues.items():
            for packet, hop in queue:
                edge = lookup[node, packet["route"][hop + 1]]
                if packet["bytes"] <= edge["bytes_per_slot"] and link_available(node, edge["to"]):
                    priority = config.get("priorities", {}).get(packet["class"], 0)
                    candidates.append((-priority, packet["created_s"], packet["id"], node, packet, hop, edge))
        selected = []
        for _, _, identity, node, packet, hop, edge in sorted(candidates):
            key = edge["from"], edge["to"]
            resources = edge.get("resources", [])
            if key in used_links or any(remaining[r] <= 0 for r in resources):
                continue
            used_links.add(key)
            for resource in resources:
                remaining[resource] -= 1
            selected.append((identity, node, packet, hop, edge))
        collisions = set()
        for i, first in enumerate(selected):
            beam = first[4].get("beam")
            if not beam:
                continue
            for j in range(i + 1, len(selected)):
                other = selected[j][4].get("beam")
                if not other or beam["channel"] != other["channel"]:
                    continue
                p = ground_ecef_m(beam["latitude_deg"], beam["longitude_deg"])
                q = ground_ecef_m(other["latitude_deg"], other["longitude_deg"])
                if angular_separation(p, q) <= max(beam["interference_radius_deg"], other["interference_radius_deg"]):
                    collisions.update((i, j))
        for i, (identity, node, packet, hop, edge) in enumerate(selected):
            if i in collisions:
                events.append(dict(time_s=time, packet=identity, event="interference",
                                   node=node, destination=edge["to"]))
                continue
            queues[node].remove((packet, hop))
            events.append(dict(time_s=time, packet=identity, event="transmitted",
                               node=node, destination=edge["to"], technology=edge["technology"]))
            arrivals[time + 1].append((packet, hop + 1))
        time += 1
        if sparse:
            while starts and starts[-1] < time:
                starts.pop()
            # Transfers arrive one slot later; process these before jumping.
            if time not in arrivals:
                wake = starts[-1] if starts else duration
                for node, queue in queues.items():
                    for packet, hop in queue:
                        edge = lookup[node, packet["route"][hop + 1]]
                        wake = min(wake, packet["deadline_s"], _next_window(edge, time, duration))
                time = wake
    events.sort(key=lambda event: event["time_s"])
    return dict(delivered=delivered, discarded=discarded,
                retained=sorted(p["id"] for q in queues.values() for p, _ in q),
                in_flight=sorted(p["id"] for p, _ in arrivals[duration]),
                offered=len(offered), events=events)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = simulate(json.loads(args.scenario.read_text()))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(f"{len(result['delivered'])}/{result['offered']} packets delivered")


if __name__ == "__main__":
    main()
