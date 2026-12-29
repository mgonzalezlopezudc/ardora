# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a self-contained comparison of the four maritime studies from reduced data."""
import argparse
import base64
import csv
from html import escape
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
AUDIT = ROOT / "audit"


def table(path):
    with (AUDIT / path).open() as stream:
        return list(csv.DictReader(stream))


def cell(value, limit, decimals):
    if not 0 <= value <= limit:
        raise ValueError(f"{value} outside 0 to {limit}")
    return (f'<span class="value">{value:,.{decimals}f}</span>'
            f'<span class="axis" aria-hidden="true"><i style="width:{100 * value / limit:.4f}%"></i></span>')


def panel(name, columns, rows, caption):
    columns = list(columns)
    heading = "".join(f'<th scope="col">{escape(title)}<small>0 – {limit:,}</small></th>'
                      for title, limit, _ in columns)
    body = []
    for label, *values in rows:
        cells = "".join(f'<td data-label="{escape(title)}" data-scale="0–{limit:,}">{cell(value, limit, digits)}</td>'
                        for value, (title, limit, digits) in zip(values, columns, strict=True))
        body.append(f'<tr><th scope="row">{escape(label)}</th>{cells}</tr>')
    if not body:
        raise ValueError("empty comparison")
    return (f'<section><h3>{escape(name)}</h3><table><thead><tr><th>Comparison</th>{heading}</tr></thead>'
            f'<tbody>{"".join(body)}</tbody></table><p>{escape(caption)}</p></section>')


def sharing():
    cases = table("coexistence/uncertainty/frontier.csv")
    policies = {"exclusive": "Exclusive A", "fixed": "Shared C", "feedback": "Feedback", "predictive": "Forecast"}
    for key, name in (("pooled", "All conditions"), ("both_ideal", "Both radios · ideal"),
                      ("both_impaired", "Both radios · impaired"), ("one_ideal", "One radio · ideal"),
                      ("one_impaired", "One radio · impaired")):
        rows = [r for r in cases if r["coverage"] == key]
        if [r["policy"] for r in rows] != list(policies):
            raise ValueError(key)
        total = 48 * int(rows[0]["runs"])
        yield panel(name, [("Terrestrial loss (%)", 3, 2), ("Satellite delay (s)", 60, 2)],
                    [(policies[r["policy"]], 100 * float(r["loss_mean"]), float(r["delay_s_mean"])) for r in rows],
                    f"{total:,} terrestrial messages per policy. Unconfirmed satellite requests cost 60 s. "
                    "Impaired reports can arrive late, out of order, with power errors or not at all.")


def warnings():
    rows = table("ocean/xi/summary.csv")
    policies = {"original/adaptive": "Latest only", "original/reconstruct": "Reconstruct",
                "original/tolerant": "Three of four", "oldest/reconstruct": "Oldest first",
                "retry/reconstruct": "Retry + history"}
    for mode, name in (("separated", "Bias pulses 60 min apart"), ("persistent", "Bias pulses 20 min apart")):
        data = {r["arm"]: r for r in rows if r["case"] == f"mixed-shared-{mode}-2-9000"}
        yield panel(name, [("Detected patches", 1200, 0), ("Unmatched alarms", 1200, 0)],
                    [(name, int(data[key]["hits"]), int(data[key]["unmatched"])) for key, name in policies.items()],
                    "40 calendars of 30 days, one patch per day. The gateway admits two readings per frame. "
                    "A repeat can use a fresh channel draw and consumes energy. Feedback is free in this model.")


def acoustics():
    data = json.loads((AUDIT / "ocean/acousticsensitivity/paired.json").read_text())
    for name, options, note in [
            ("Outage structure", {"independent": "Independent", "temporal": "Persistent site",
                                  "spatial": "Shared tile", "spatiotemporal": "Persistent tile", "sector": "Whole sector"},
             "Every site has a 25% chance of failure. Neighbours in the same tile can lose all four reports together."),
            ("Physical assumptions", {"direct": "Direct", "burst": "+ Noise bursts", "echo": "+ Surface echo",
                                      "doppler": "+ Doppler", "timing": "+ Timing error"},
             "Each row adds an effect at 1 km. The echo adds power in this model. The combined timing penalty is synthetic.")]:
        yield panel(name, [("Packet loss (%)", 100, 2), ("Whole tile lost (%)", 100, 2)],
                    [(label, 100 * data[k]["rates"]["loss"], 100 * data[k]["rates"]["whole_tile"])
                     for k, label in options.items()], f"36,864 opportunities in 32 deployments. {note}")


def routes():
    rows = table("ocean/contactstudy/routes.csv")
    policies = {"ter": "Terrestrial VDE", "sat": "Satellite VDE", "dtn": "Vessel only",
                "contact": "Fastest feasible", "energy": "Lowest cost", "hybrid": "Alarm reserve"}
    for hops in (2, 1):
        for budget in (24, 216):
            data = {r["policy"]: r for r in rows if int(r["hops"]) == hops and float(r["budget_j"]) == budget}
            name = "Acoustic relay" if hops == 2 else "Direct acoustic"
            yield panel(f"{name} · {budget} J per buoy", [("Timely readings", 144, 2), ("Urgent subset", 36, 2)],
                        [(label, float(data[k]["hits"]), float(data[k]["urgent"])) for k, label in policies.items()],
                        "Mean counts across 48 deployments. Of 144 readings, 36 expire after eight seconds. "
                        "Each buoy pays for its own handoffs. Underwater transmission costs are excluded.")


def build():
    studies = [
        ("Spectrum", "Who can veto a satellite transmission?",
         "When both radios reported, the forecast preserved every terrestrial delivery. "
         "All 53 losses across the forecast trials occurred at the unmonitored receiver.",
         "Native VDES simulation · 12 paired seeds", "coexistence/uncertainty", sharing),
        ("Warnings", "Can an older reading recover a warning?",
         "Reconstructing consecutive frames recovered 49 detections. Shorten the gap between bias pulses "
         "to see why extra detections can also bring extra alarms.",
         "Observatory XI · packet history replay", "ocean/xi", warnings),
        ("Acoustics", "When do four sensors go silent together?",
         "A similar packet loss rate can conceal a large difference in the chance of losing "
         "every observation in a group of four sensors.",
         "Paired synthetic channels · receiver sensitivity", "ocean/acousticsensitivity", acoustics),
        ("Routes", "Which route protects urgent readings?",
         "The fastest feasible service can exhaust the buoy’s energy early. Increase the budget "
         "to see when paying for shorter delivery becomes worthwhile.",
         "Synthetic contacts · native service delays", "ocean/contactstudy", routes)]
    chapters = []
    for index, (name, title, lead, method, source, panels) in enumerate(studies, 1):
        chapters.append(f'<article data-name="{name}"><header>0{index} &nbsp; / &nbsp; {method}</header>'
                        f'<h2>{title}</h2><p class="lead">{lead}</p>{"".join(panels())}'
                        f'<footer>Methods and uncertainty &nbsp; · &nbsp; audit/{source}/README.md</footer></article>')
    logo = base64.b64encode((ROOT / "images/brand/ARDORA-emblem.svg").read_bytes()).decode()
    return HERE.joinpath("comparison.html").read_text().replace("<!-- studies -->", "".join(chapters)).replace("LOGO", logo)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.output.resolve() == HERE / "comparison.html":
        parser.error("Choose an output path separate from the template")
    args.output.write_text(build(), encoding="utf-8")
