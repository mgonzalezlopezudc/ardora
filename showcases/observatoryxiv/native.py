# SPDX-License-Identifier: LGPL-3.0-or-later
"""Join the native radio and DTN recorder streams, configuration and energy meters."""
from collections import Counter, defaultdict
import json
from math import isclose

from showcases.observatoryxiv.campaign import ALLOWANCE, STOP, check, windows
from showcases.observatoryxiv.study import COST, DELAY, choices
from showcases.observatoryxiii.study import OFFERS, LIFETIME, SECOND, SITES, capture, scores
from showcases.observatoryxii.run import MODEMS, SENSORS, integral, transmissions
from examples.maritimegateway.scripts.observation_freshness import read_observation


def packets(case, policy, events, radio, bundles):
    history = {key: {} for key in OFFERS}
    busy, receipts = {}, defaultdict(list)
    for event in events:
        stage = event["event"]
        if stage in ("queue", "sourceTotal", "finished"):
            continue
        key = int(event["source_id"]), int(event["sequence"])
        check(key in history and stage not in history[key], f"{case}: unknown or repeated {key}/{stage}")
        history[key][stage] = event
        bearer = event["bearer"]
        if stage == "handoff":
            check(bearer in COST and bearer not in busy and event["request_id"], f"{case}: invalid handoff")
            busy[bearer] = (key, event["request_id"])
        if stage == "completion":
            check(busy.pop(bearer, None) == (key, event["request_id"]), f"{case}: unpaired completion")
    check(not busy, f"{case}: incomplete native handoff")
    for group, is_bundle in ((radio, False), (bundles, True)):
        for event in group:
            key = int(event["source_id"]), int(event["sequence"])
            check(key in history and "handoff" in history[key] and
                  is_bundle == (history[key]["handoff"]["bearer"] == "dtn"), f"{case}: unexpected receipt")
            receipts[key].append(event)

    rows = []
    for key, sent in OFFERS.items():
        source, scan = key
        stages = history[key]
        route = stages.get("handoff", {}).get("bearer")
        required = {"sent", "admission"} | ({"handoff", "completion"} if route else set())
        check(set(stages) == required, f"{case}/{key}: wrong stages")
        offer = stages["sent"]
        wire = offer["wire_hex"]
        data = read_observation(sent, wire)
        check(offer["bearer"] == "acoustic" and offer["ready_mask"] == "1"
              and data.identity == key and data.generation == sent and data.wire[23:] == f"HIGH{source:06}".encode()
              and all(r["wire_hex"] == wire for k, r in stages.items() if k != "completion")
              and all(r["wire_hex"] == wire for r in receipts[key]), f"{case}/{key}: changed observation")
        times = {k: v["time_ticks"] for k, v in stages.items()}
        deadline = (sent + LIFETIME) * SECOND
        check(times["sent"] == sent * SECOND < times["admission"] < deadline, f"{case}/{key}: invalid offer")
        result = int(stages["completion"]["result"]) if route else None
        if route:
            check(times["admission"] <= times["handoff"] <= times["completion"], f"{case}/{key}: invalid handoff")
            check(all(times["handoff"] < r["time_ticks"] < deadline for r in receipts[key]),
                  f"{case}/{key}: invalid receipt time")
            if route == "dtn":
                start, end = (114, 122) if case == "ShipDelay" else (98, 106)
                # The two contacts have sufficient capacity for this six-report workload.
                timely = times["handoff"] < 88 * SECOND and start * SECOND < deadline
                check(result == 0 and timely == bool(receipts[key])
                      and all(start * SECOND <= r["time_ticks"] < end * SECOND for r in receipts[key]),
                      f"{case}/{key}: invalid bundle admission or contact")
            elif route == "sat" and result == 3:
                # VDE_EXPIRED closes the local request. An earlier shore
                # receipt still counts, independently checked against the ground handoff.
                check(times["completion"] == deadline, f"{case}/{key}: wrong satellite expiry")
            else:
                check(result == 0 and receipts[key], f"{case}/{key}: inconsistent endpoint result")
        if receipts[key]:
            times["receipt"] = min(r["time_ticks"] for r in receipts[key])
        outcome = ("delivered" if receipts[key] else "queue_expiry" if not route else
                   "contact_expiry" if route == "dtn" else "shore_expiry")
        mask = int(stages["handoff"]["ready_mask"]) if route else None
        rows.append(dict(scenario=case, policy=policy, source=source, site=SITES[source], scan=scan, high=True,
                         bearer=route, outcome=outcome, ready_mask=mask,
                         **{k + "_ps": times.get(k) for k in ("sent", "admission", "handoff", "receipt", "completion")},
                         completion_result=result))
    return rows, len(radio) + len(bundles) - sum(bool(v) for v in receipts.values())


def records(work, config):
    values, vectors, traces = {}, {}, {}
    lines = (work / f"{config}.sca").read_text().splitlines()
    for line in lines:
        if line.startswith(("scalar RecoveryNetwork.", "par RecoveryNetwork.")):
            _, module, key, value = line.split(maxsplit=3)
            values[module.removeprefix("RecoveryNetwork."), key] = value
    with (work / f"{config}.vec").open() as stream:
        check(next(stream).strip() == "version 3" and next(stream).strip() == lines[1]
              and lines[1].startswith(f"run {config}-0-"), "Inconsistent run identifiers")
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector" and fields[3] in ("powerConsumption:vector", "transmissionState:vector"):
                module = fields[2].removeprefix("RecoveryNetwork.")
                vectors[fields[1]] = module
                traces[module] = []
            elif fields[0] in vectors:
                traces[vectors[fields[0]]].append(tuple(map(float, fields[2:4])))
    return values, traces


def energy(values, traces):
    measured = {}
    for node in (*MODEMS, "vessel"):
        storage = node + ".energyStorage"
        measured[node] = integral(traces[storage])
        check(isclose(measured[node], STOP * float(values[storage, "powerConsumption:timeavg"]), abs_tol=1e-8),
              f"{node}: inconsistent power integration")
    radio = {}
    for name, idle, active in (("ter", .5, 25), ("sat", .4, 12)):
        states = traces[f"vessel.{name}Radio.transmitter"]
        check(states and states[0] == (0, 1), f"{name}: missing initial VDE transmitter state")
        duty = sum(end - start for start, end in transmissions(states))
        radio[name + "_tx_s"] = duty
        radio[name + "_tx_J"] = idle * STOP + (active - idle) * duty
    check(isclose(measured["vessel"], radio["ter_tx_J"] + radio["sat_tx_J"], abs_tol=1e-8),
          "Inconsistent VDE energy")
    return dict(acoustic_J=sum(measured[node] for node in MODEMS), sensor_modems_J=sum(measured[n] for n in SENSORS),
                auv_modem_J=measured["relay"], buoy_modem_J=measured["gateway"], vde_tx_J=measured["vessel"], **radio)


def check_run(values, case, policy, rows, duplicates, spent):
    gateway = "gateway.app[0]"
    initial = ALLOWANCE.get(case, 18000)

    def parameter(node, key):
        return json.loads(json.loads(values[node, key]))

    for path, (start, end) in windows(case, policy).items():
        name = "vde" if path == "ter" else path
        check(parameter(gateway, name + "Availability") == f"{start}s {end}s"
              and values[gateway, path + "EstimatedDelay"] == f"{DELAY[path]}s"
              and values[gateway, path + "AttemptEnergy"] == f"{COST[path] / 1000:g}J"
              and values[gateway, path + "DeliveryProbability"] == "1", f"{case}: changed {path} controls")
    check(parameter(gateway, "waitPolicy") == policy and values[gateway, "attemptAllowance"] == f"{initial}mJ"
          and values[gateway, "serviceInterval"] == "1s" and values[gateway, "maxRecordAge"] == f"{LIFETIME}s"
          and values[gateway, "waitLimit"] == "11s" and values[gateway, "shortWait"] == "3s"
          and values[gateway, "memoryInterval"] == "12s" and values["relay.mobility", "speed"] == "1mps"
          and parameter("gateway.app[1]", "contacts") == "0 72 88"
          and parameter("collector.app[0]", "contacts") == ("1 114 122" if case == "ShipDelay" else "1 98 106"),
          f"{case}/{policy}: wrong experimental controls")
    counts = Counter(r["bearer"] for r in rows)
    received = Counter(r["bearer"] for r in rows if r["receipt_ps"] is not None)
    sat_expired = [r for r in rows if r["bearer"] == "sat" and r["completion_result"] == 3]
    taken = sum(r["bearer"] == "dtn" and r["handoff_ps"] < 88 * SECOND for r in rows)
    for module, key, expected in (
        ("relay.wlan[1].mac", "sentDownPk:count", 6), (gateway, "accepted", 6),
        (gateway, "remainingMilliJoules", initial - spent), (gateway, "expiredInQueue", counts[None]),
        (gateway, "queued", 0), (gateway, "vdeCompletedSuccess", received["ter"]),
        (gateway, "satSuccess", counts["sat"] - len(sat_expired)), (gateway, "satFailure", len(sat_expired)),
        ("satellite.satApp", "groundHandoffs", counts["sat"]),
        ("shore.app[0]", "expiredAtShore", counts["sat"] - received["sat"]),
        (gateway, "dtnAdmitted", counts["dtn"]),
        ("gateway.agent", "accepted", counts["dtn"]), ("gateway.agent", "expired", counts["dtn"]),
        ("gateway.app[1]", "submitted", taken), ("collector.agent", "accepted", taken),
        ("collector.agent", "expired", taken), ("collector.app[0]", "submitted", received["dtn"]),
        ("shore.agent", "delivered", received["dtn"]), ("shore.app[2]", "unique", received["dtn"]),
        ("shore.app[0]", "unique", received["ter"] + received["sat"]),
    ):
        check(int(values[module, key]) == expected, f"{case}/{policy}: wrong {module} {key}")
    check(duplicates == sum(int(values[f"shore.app[{i}]", "duplicates"]) for i in (0, 2)), "Duplicate count")
    return dict(relay_tx=6, admitted=6, expired_in_queue=counts[None], terrestrial=counts["ter"],
                satellite=counts["sat"], bundles=counts["dtn"], collected=taken, forwarded=received["dtn"],
                duplicates=duplicates, allowance_mJ=initial, attempt_mJ=spent, remaining_mJ=initial - spent)


def analyze(work, case, policy):
    config = "Wait" + case
    events, radio = capture(work / f"{config}.csv")
    other, bundles = capture(work / f"{config}-dtn.csv")
    check(events == other, f"{case}: inconsistent recorder histories")
    rows, duplicates = packets(case, policy, events, radio, bundles)
    trace = choices(work / "choices.csv", case, policy, rows)
    spent = sum(r["charge_mJ"] for r in trace)
    values, traces = records(work, config)
    counts = check_run(values, case, policy, rows, duplicates, spent)
    expired = sum(r["completion_result"] == 3 and r["receipt_ps"] is not None for r in rows)
    metrics = dict(scenario=case, policy=policy, **scores(rows), **counts, **energy(values, traces),
                   sat_expired_with_receipt=expired, expired_at_shore=int(values["shore.app[0]", "expiredAtShore"]))
    return rows, metrics, trace
