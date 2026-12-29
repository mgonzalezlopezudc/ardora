# SPDX-License-Identifier: LGPL-3.0-or-later
"""Join the two native sinks, check infrastructure state and evaluate warning resilience."""
from collections import Counter
import csv
import json
from math import isclose
from xml.etree import ElementTree

from examples.maritimegateway.scripts.observation_freshness import freshness, read_observation
from showcases.observatoryxii.run import MODEMS, SECOND, SITES, STOP, check, decisions, integral, transmissions
from showcases.observatoryxiii.run import CASES, MATRIX, TER, SAT, DTN

START = 63
INTERVAL = 12
LIFETIME = 40
OFFERS = {(source, scan): START + 3 * index + scan * INTERVAL
          for scan in range(2) for index, source in enumerate(SITES)}
RESTORE = {"CoastRestore": SAT | DTN, "CoastRestoreSat": SAT, "CoastRestoreShip": DTN,
           "CoastRestoreAlone": 0}
# Earliest ranks ready paths by their configured delay estimates.
BEARERS = {"ter": TER, "sat": SAT, "dtn": DTN}


def service(case, bit):
    if case in RESTORE and bit == TER:
        return 74, 90
    mask = MATRIX.get(case, RESTORE.get(case, SAT | DTN if case == "ShipDelay" else TER | SAT | DTN))
    return (64, 90) if bit & mask else (0, 1)


def capture(path):
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    for row in rows:
        row["time_ticks"] = int(row["time_ticks"])
        check(row["scale_exp"] == "-12", "Expected picosecond capture")
    times = [r["time_ticks"] for r in rows]
    check(times and times == sorted(times) and times[0] == 0 and times[-1] == STOP * SECOND
          and rows[-1]["event"] == "finished", f"{path}: invalid capture window")
    sink = [r for r in rows if r["event"] == "receipt"]
    check([r["result"] for r in rows if r["event"] == "sinkTotal"] == [str(len(sink))]
          and sorted((int(r["source_id"]), r["result"]) for r in rows if r["event"] == "sourceTotal")
          == [(i, "2") for i in SITES], f"{path}: wrong endpoint totals")
    return [r for r in rows if r["event"] not in ("sinkTotal", "receipt")], sink


def packets(case, events, radio, bundles):
    # Reconstruct readiness at the instant of each handoff. A radio request
    # remains outstanding until completion, even if shore has already received it.
    history = {key: {} for key in OFFERS}
    busy = {}
    for row in events + radio + bundles:
        stage = row["event"]
        if stage in ("queue", "sourceTotal", "finished"):
            continue
        key = int(row["source_id"]), int(row["sequence"])
        check(key in history and stage not in history[key], f"{case}: duplicate or unknown identity {key}")
        history[key][stage] = row
        bearer = row["bearer"]
        if stage == "handoff":
            mask = 0
            for name, bit in BEARERS.items():
                start, end = service(case, bit)
                if start * SECOND <= row["time_ticks"] < end * SECOND and name not in busy:
                    mask |= bit
            first = next((name for name, flag in BEARERS.items() if mask & flag), None)
            check(mask and int(row["ready_mask"]) == mask and bearer == first and row["request_id"],
                  f"{case}: unexpected service selection")
            busy[bearer] = (key, row["request_id"])
        elif stage == "completion":
            check(busy.pop(bearer, None) == (key, row["request_id"]) and row["result"] == "0",
                  f"{case}: unpaired or failed service completion")
    check(not busy, f"{case}: unclosed service request")

    rows = []
    for key, sent in OFFERS.items():
        source, scan = key
        stages = history[key]
        times = {k: v["time_ticks"] for k, v in stages.items()}
        check(times.get("sent") == sent * SECOND and stages["sent"]["bearer"] == "acoustic"
              and stages["sent"]["ready_mask"] == "1", f"{case}: wrong offered observation {key}")
        wire = stages["sent"]["wire_hex"]
        observation = read_observation(sent, wire)
        check(observation.identity == key and observation.generation == sent
              and observation.wire[23:] == f"HIGH{source:06}".encode()
              and all(r["wire_hex"] == wire for k, r in stages.items() if k != "completion"),
              f"{case}: changed observation {key}")
        admitted = case != "RelayRestart" and (scan == 1 or case not in ("RelayRecovery", "GatewayRestart"))
        queued_out = case == "NoShore" or (case == "SatelliteAlone" and key != (42, 0))
        missed_contact = case == "ShipDelay" and not scan and source != 42
        expected = {"sent"}
        if admitted:
            expected.add("admission")
            if not queued_out:
                expected.update(("handoff", "completion"))
                if not missed_contact:
                    expected.add("receipt")
        check(set(stages) == expected, f"{case}/{key}: wrong stages {list(stages)}")
        route = stages["handoff"]["bearer"] if "handoff" in stages else None
        if admitted:
            check(times["sent"] < times["admission"], "Admission before offer")
        if route:
            check(times["admission"] <= times["handoff"] <= times["completion"], "Invalid service ordering")
        if "receipt" in stages:
            check(times["handoff"] < times["receipt"] < (sent + LIFETIME) * SECOND
                  and (stages["receipt"] in bundles) == (route == "dtn"), "Invalid receipt time or sink")
            if route == "dtn":
                start, end = (114, 122) if case == "ShipDelay" else (98, 106)
                check(start * SECOND <= times["receipt"] < end * SECOND, "Outside collector contact")
        outcome = ("delivered" if "receipt" in stages else "contact_expiry" if missed_contact
                   else "queue_expiry" if queued_out else "no_admission")
        rows.append(dict(case=case, source=source, site=SITES[source], scan=scan, high=True,
                         bearer=route, outcome=outcome, ready_mask=stages.get("handoff", {}).get("ready_mask"),
                         **{k + "_ps": times.get(k) for k in ("sent", "admission", "handoff", "receipt", "completion")}))
    return rows


def check_scenario(case, values):
    def parameter(node, key):
        return json.loads(json.loads(values[node, key]))

    script = json.loads(values["scenarioManager", "script"])
    tree = ElementTree.fromstring(script.removeprefix("xml('").removesuffix("')").replace("\\n", "\n"))
    expected = []
    if case in ("RelayRestart", "RelayRecovery", "GatewayRestart"):
        action, module = ("shutdown", "gateway.app[0]") if case == "GatewayRestart" else ("crash", "relay")
        expected = [(action, module, "62s"), ("startup", module, "73s")]
    check([(e.tag, e.get("module"), e.get("t")) for e in tree] == expected, f"{case}: wrong interruption")
    for key, bit in (("vdeAvailability", TER), ("satAvailability", SAT), ("dtnAvailability", DTN)):
        start, end = service(case, bit)
        check(parameter("gateway.app[0]", key) == f"{start}s {end}s", f"{case}: wrong service window")
    for bearer, delay in zip(BEARERS, ("5s", "12s", "18s")):
        check(values["gateway.app[0]", bearer + "EstimatedDelay"] == delay, f"{case}: wrong delay prior")
    check(parameter("collector.app[0]", "contacts") == ("1 114 122" if case == "ShipDelay" else "1 98 106")
          and parameter("gateway.app[1]", "contacts") == "0 72 88"
          and parameter("relay.wlan[1].radio", "initialRadioMode") == ("receiver" if case == "RelayRecovery" else "off")
          and values["relay.mobility", "speed"] == "1mps"
          and values["gateway.app[0]", "maxRecordAge"] == f"{LIFETIME}s", f"{case}: wrong control")


def measurements(work, case, rows):
    values = {}
    lines = (work / f"{case}.sca").read_text().splitlines()
    for line in lines:
        if line.startswith(("scalar RecoveryNetwork.", "par RecoveryNetwork.")):
            _, module, key, value = line.split(maxsplit=3)
            values[module.removeprefix("RecoveryNetwork."), key] = value
    vectors, traces = {}, {}
    with (work / f"{case}.vec").open() as stream:
        check(next(stream).strip() == "version 3" and next(stream).strip() == lines[1]
              and lines[1].startswith(f"run {case}-0-"), "Wrong scalar or vector run")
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

    check_scenario(case, values)
    energy = {}
    for node in (*MODEMS, "vessel"):
        storage = node + ".energyStorage"
        energy[node] = integral(traces[storage])
        check(isclose(energy[node], STOP * float(values[storage, "powerConsumption:timeavg"]), abs_tol=1e-8),
              f"{node}: inconsistent power integration")
    radio = {}
    for name in ("ter", "sat"):
        points = traces[f"vessel.{name}Radio.transmitter"]
        check(points and points[0] == (0, 1), f"{case}: missing initial VDE transmitter state")
        radio[name] = sum(t1 - t0 for t0, t1 in transmissions(points))
    # Independently integrate the two transmitters from their state changes.
    expected = .9 * STOP + (25 - .5) * radio["ter"] + (12 - .4) * radio["sat"]
    check(isclose(energy["vessel"], expected, abs_tol=1e-8), "Inconsistent VDE energy")
    counts = Counter(r["bearer"] for r in rows)
    dtn = counts["dtn"]
    forwarded = sum(r["bearer"] == "dtn" and r["receipt_ps"] is not None for r in rows)
    admitted = sum(r["admission_ps"] is not None for r in rows)
    expired = sum(r["outcome"] == "queue_expiry" for r in rows)
    relay_tx = {"RelayRestart": 0, "RelayRecovery": 3}.get(case, 6)
    wrong_port = 3 if case == "GatewayRestart" else 0
    for module, key, expected in (
        ("relay.wlan[1].mac", "sentDownPk:count", relay_tx),
        ("gateway.udp", "droppedPkWrongPort:count", wrong_port),
        ("gateway.wlan[1].mac", "sentDownPk:count", wrong_port),
        ("gateway.app[0]", "accepted", admitted), ("gateway.app[0]", "expiredInQueue", expired),
        ("gateway.app[0]", "queued", 0), ("gateway.app[0]", "vdeCompletedSuccess", counts["ter"]),
        ("gateway.app[0]", "satSuccess", counts["sat"]), ("gateway.app[0]", "dtnAdmitted", dtn),
        ("gateway.app[1]", "submitted", dtn), ("collector.agent", "accepted", dtn),
        ("collector.agent", "expired", dtn), ("collector.agent", "storedBytes", 0),
        ("collector.app[0]", "submitted", forwarded), ("shore.agent", "delivered", forwarded),
    ):
        check(int(values[module, key]) == expected, f"{case}: wrong {module} {key}")
    return dict(relay_tx=relay_tx, admitted=admitted, expired_in_queue=expired,
                terrestrial=counts["ter"], satellite=counts["sat"], bundles=dtn, forwarded=forwarded,
                acoustic_J=sum(energy[node] for node in MODEMS), auv_modem_J=energy["relay"],
                vde_tx_J=energy["vessel"], ter_tx_s=radio["ter"], sat_tx_s=radio["sat"])


def scores(rows):
    delivered = [r for r in rows if r["receipt_ps"] is not None]
    area = duration = fresh = overtaken = 0
    for site in SITES.values():
        arrivals = sorted((r["receipt_ps"] / SECOND, r["sent_ps"] / SECOND)
                          for r in delivered if r["site"] == site)
        result = freshness(arrivals, START, STOP)
        area += result["areaSecondsSquared"] or 0
        duration += result["definedSeconds"]
        latest, end = -1, START
        for now, stamp in arrivals:
            overtaken += stamp < latest
            latest = max(latest, stamp)
            until = min(STOP, stamp + INTERVAL)
            fresh += max(0, until - max(now, end))
            end = max(end, until)
    denominator = (STOP - START) * len(SITES)
    warning = decisions(rows)
    delays = [(r["receipt_ps"] - r["sent_ps"]) / SECOND for r in delivered]
    return dict(offered=len(rows), received=len(delivered), delivery_fraction=len(delivered) / len(rows),
                warning_delay_s=warning - START if warning is not None else None,
                mean_age_at_receipt_s=sum(delays) / len(delays) if delays else None,
                mean_information_age_s=area / duration if duration else None,
                defined_fraction=duration / denominator, fresh_fraction=fresh / denominator,
                overtaken=overtaken)


def analyze(work, case):
    events, radio = capture(work / f"{case}.csv")
    other, bundles = capture(work / f"{case}-dtn.csv")
    check(events == other, f"{case}: inconsistent recorder histories")
    rows = packets(case, events, radio, bundles)
    result = dict(case=case, **scores(rows), **measurements(work, case, rows))
    check((result["warning_delay_s"] is None) == (case in ("NoShore", "SatelliteAlone", "RelayRestart")),
          f"{case}: unexpected warning outcome")
    return rows, result


def resilience(summary):
    check(tuple(row["case"] for row in summary) == CASES, "Incomplete or repeated case")
    cells = {MATRIX[r["case"]]: r for r in summary if r["case"] in MATRIX}
    output = []
    for q in (0, .1, .5, 1):
        for dependence in ("independent", "shared"):
            weights = {mask: ((1 - q) ** mask.bit_count() * q ** (3 - mask.bit_count())
                              if dependence == "independent" else {14: 1 - q, 0: q}.get(mask, 0))
                       for mask in cells}
            check(isclose(sum(weights.values()), 1), "Unbalanced service distribution")
            for name, enabled in (("coast", TER), ("coast+sat", TER | SAT), ("coast+ship", TER | DTN),
                                  ("all", TER | SAT | DTN)):
                delivery = warning = prompt = delay = 0
                for mask, weight in weights.items():
                    cell = cells[mask & enabled]
                    delivery += weight * cell["delivery_fraction"]
                    t = cell["warning_delay_s"]
                    if t is not None:
                        warning += weight
                        prompt += weight * (t <= 20)
                        delay += weight * t
                output.append(dict(outage_probability=q, dependence=dependence, services=name,
                                   delivery_probability=delivery, warning_probability=warning,
                                   warning_within_20s_probability=prompt,
                                   mean_delay_given_warning_s=delay / warning if warning else None))
    return output
