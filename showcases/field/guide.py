#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
# /// script
# requires-python = ">=3.11"
# dependencies = ["docutils==0.23.2", "weasyprint==70.0"]
# ///
"""Build the printable field guide from the walkthroughs and recorded Qtenv stops."""

import csv
from html import escape
from pathlib import Path
import re
from xml.etree import ElementTree as ET

from docutils.core import publish_parts
from weasyprint import HTML

HERE = Path(__file__).resolve().parent
DOC = HERE / "doc"
SITE = "https://mgonzalezlopezudc.github.io/ardora/"
GUIDE = SITE + "showcases/field/doc/"

# Each comparison fits on one printed sheet. The detailed trace follows the four comparisons.
PLACES = {
    "canyon": dict(
        name="Monterey Canyon", region="California", question="Can a camera beat a sediment flow?",
        map="Follow the gold arrow from the relay to MS2. The coral dot on the timeline shows when the sediment "
            "reached MS2. The gold dot gives the camera start time.",
        result="The first burst is for the relay. The relay waits until 1,801 s to send a new packet to MS2. In "
               "January the flow reaches MS2 first. In September the same wait leaves almost eight minutes to "
               "spare.",
        try_it="Compare JanuaryWindow and SeptemberWindow with January and September. Removing the wait "
               "cuts delivery to under six seconds. The camera starts as soon as its application receives the alert.",
        source="The simulation fixes both moorings in place. In the field MS1 broke loose in January. The "
               "profilers sampled every 30 seconds, so the simulated precision does not apply to the observed "
               "flow. Relief from USGS, CSUMB and MBARI."),
    "gate": dict(
        name="Golden Gate", region="San Francisco Bay", question="Which message tells the crew where the ferries are?",
        map="The orange arrow carries the ferry update from shore to the inbound ship. The tracks show all "
            "three vessels. In Qtenv the chart counts fixes for the inbound ship alone.",
        result="The Automatic Identification System (AIS) provides positions. Terrestrial VHF data exchange "
               "(VDE-TER) carries the texts. In Confirmed, type 13 acknowledges receipt (ACK). Type 92 carries "
               "the answer. The scenario schedules the answer at 670 s.",
        try_it="Switch from Confirmed to Unconfirmed. The ship now finishes about 4.3 microseconds before shore "
               "receives the question. Check shore’s log to establish reception.",
        source="Archived tracks from 15 June 2023 drive vessel movement. ARDORA generates the 1,497 reports "
               "received at shore. Identities, texts and response timing are fictional. Contains modified "
               "Copernicus Sentinel data 2025."),
    "reef": dict(
        name="Heron Reef", region="Australia", question="Why does the first relay to hear the sensor stay quiet?",
        map="The arrow follows the third reading from relay B to Heron Island. The counter still shows two "
            "because the third reading is in transit.",
        result="A is 1 m below the surface and B is 3 m down. Depth-based routing gives A a shorter wait. When "
               "B hears A forward a reading, B cancels its own copy. At 1,170 s A goes offline.",
        try_it="Compare Reef, ReefOutage and ReefIsolated. In the last run B still listens but cannot forward. "
               "Its idle receiver alone draws 0.1 W, or 360 J in an hour.",
        source="The island station inspired this experiment. The four acoustic nodes, repeated 25.4 °C test "
               "reading, failure and power settings are illustrative. Energy covers the radios only. Contains "
               "modified Copernicus Sentinel data 2026."),
    "axial": dict(
        name="Axial Seamount", region="Northeast Pacific", question="How can a slower route arrive at the same time?",
        map="The marker on the curve selects one depth reading at Central Caldera. The arrow shows the buoy "
            "sending it to the satellite. The shore station is still waiting.",
        result="The sensor sends a depth reading at 64 s. The ground relay stores it as a Bundle Protocol "
               "version 7 bundle. Both routes reach the relay before its scheduled link to shore opens at 110 "
               "s.",
        try_it="Compare Cable, Backup and Missed. In Missed the only contact closes at 2 seconds. The satellite still "
               "hands the reading to the ground, but the shore application receives nothing by 240 s.",
        source="The real observatory used a cable. The backup uses synthetic orbits. The runs omit switching "
               "time. Only the 07:30 UTC sample on 24 April 2015 enters the packet. Data from NSF Ocean "
               "Observatories Initiative. Relief derived from GMRT Synthesis (CC BY 4.0)."),
}

# Key the interpretation to the capture, so an inserted stop cannot shift the explanations.
STOPS = {
    "canyon-13": ("How long does one burst last?",
                  "Follow sender event #9 in the lower pane. One transmission puts a copy on the way to each modem. "
                  "At #16 the relay application accepts a 55-byte observation."),
    "canyon-19": ("Why does the camera stay idle?",
                  "The second copy of #9 reaches the modem at MS2. The address still belongs to the relay. "
                  "Watch for the relay to create a packet addressed to MS2."),
    "canyon-22": ("When can the relay send?",
                  "The forwarding window opens 1,800 s after detection. Subtract the 2.805 s spent reaching "
                  "the relay to get the time the record actually spent waiting."),
    "canyon-35": ("Did the camera beat the flow?",
                  "Subtract the 1 s detection time from the arrival time. Delivery took 1,802.820 s. "
                  "The January detections were 1,532 s apart, so the camera starts 270.820 s late."),
    "gate-11404": ("Which vessel is reporting?",
                   "Match this identity to the inbound ship. The chart counts its fixes alone. "
                   "The panel still shows the previous position because the next event has yet to run."),
    "gate-11894": ("What did the ship ask?",
                   "The text reads “Inbound at the bridge. Request ferry update.” Shore now has the question. "
                   "Look for the return frame that tells the ship it arrived."),
    "gate-11935": ("What has shore confirmed?",
                   "Step to #11936. The service reports VDE_SUCCESS for the question. The crew still needs a "
                   "separate message with the ferry update."),
    "gate-37882": ("When does the answer arrive?",
                   "Compare this payload with the type 13 acknowledgement. The answer arrives over seven "
                   "minutes later. Shore receives its own acknowledgement at #37919."),
    "gate-11886": ("Can the sender finish before the receiver?",
                   "Restart with Unconfirmed for this capture. A local success tells you when the ship "
                   "finished sending. In the other direction, the gap grows to 10.7 microseconds."),
    "reef-14": ("Which reading should you follow?",
                "Keep origin 42 and sequence 0 together. The sender changes at the next hop. Each new "
                "temperature sample gets a new sequence number, even when its value is unchanged."),
    "reef-45": ("Why does A transmit first?",
                "B hears the sensor at 1.644 s and A at 1.676 s. A advances the reading 4 m towards the "
                "surface, twice B’s gain. Its shorter timer more than makes up for hearing the sensor later."),
    "reef-55": ("What stops a second transmission?",
                "B would send at 538.444 s. Hearing A leaves about 558 ms to cancel. The island receives the "
                "first reading at #62, before B’s original deadline."),
    "reef-151": ("Who takes over after the failure?",
                 "After A crashes at #127, the sensor sends sequence 2 at 1,201 s. B hears it at #141. "
                 "No copy from a shallower relay arrives to cancel B’s timer."),
    "reef-168": ("Did B reach the island?",
                 "Match the hop address to B and the sequence to the third reading. The sink counts six "
                 "distinct readings by the end of this run. Disabling B’s forwarding reduces that count to two."),
    "axial-1569": ("How long does sound take to reach the buoy?",
                   "At 64 s the sensor sends −1,510.046 m. The 31-byte text and its 23-byte header make "
                   "a 54-byte observation. The dot on the map marks both ends of this vertical hop."),
    "axial-1811": ("Has the satellite received the reading?",
                   "The buoy’s application runs in gateway and its radio in ship[0]. The radio requests a "
                   "satellite VHF data exchange (VDE-SAT) slot. A request reserves no slot on its own."),
    "axial-1938": ("Which session belongs to the buoy?",
                   "Match the ship identifier to the request. The allocation gives the buoy permission to "
                   "send. Look for the same session number in the next data frame."),
    "axial-2215": ("Which frame carries the observation?",
                   "At #2216 the satellite application sees the 54-byte record. A fixed two-second link and "
                   "a local transfer then take it to the ground relay."),
    "axial-2302": ("Where does the reading wait?",
                   "The buoy learns of the successful satellite transfer at #2430. The relay must still wait "
                   "for the next contact with shore. That link opens at #2611."),
    "axial-2624": ("What proves delivery to shore?",
                   "Run Missed as a control. The satellite still records a ground handoff. The shore application’s "
                   "unique counter stays at zero. A local bundle copy expires in all three runs."),
}


def chapter(key):
    """Reuse the manual’s figures, field references and final comparison table."""
    source = (DOC / f"{key}.rst").read_text(encoding="utf-8")
    # Parse only standalone directives. The surrounding text uses Sphinx-specific roles.
    blocks = re.findall(r"^\.\. (?:figure|list-table)::.*\n(?:^   .*\n|^\n)*", source, re.M)
    parts = publish_parts("\n".join(blocks), writer_name="html5",
                          settings_overrides={"halt_level": 2, "file_insertion_enabled": False})
    tree = ET.fromstring("<main>" + parts["fragment"] + "</main>")
    figures = {}
    for fig in tree.findall("figure"):
        image = fig.find("img")
        caption = ET.tostring(fig.find("figcaption"), encoding="unicode", method="html")
        figures[Path(image.get("src")).name] = (image.get("alt"), caption)
    # The reef walkthrough also has an earlier table of relay timers.
    table = ET.tostring(tree.findall("table")[-1], encoding="unicode", method="html")
    links = re.findall(r"`([^`<>]+?)\s+<(https?://[^>]+)>`_", source)
    return dict(title=escape(source.splitlines()[0]), figures=figures, table=table,
                lead=escape(source.split("\n\n")[1].replace("**", "")),
                sources="  ·  ".join(f'<a href="{escape(url)}">{escape(name)}</a>' for name, url in links))


def header(place, label):
    return f"""<header><div><a href="#contents">ARDORA &nbsp; / &nbsp; FOUR PLACES AT SEA</a></div>
        <span>{place} &nbsp; / &nbsp; {label}</span></header>"""


def footer(left, right):
    return f'<footer><div>{left}</div><div>{right}</div><b class="folio"></b></footer>'


def cover(places):
    cards = ""
    for key, p in places.items():
        cards += f"""<div><a href="#{key}"><img src="{key}.jpg" alt="{p['map']}">
             <strong>{p['name']}</strong><span>{p['question']}</span></a>
             <a class="page" href="#{key}">Compare</a> &nbsp; / &nbsp;
             <a class="page" href="#{p['first']}">Trace</a></div>"""
    return f"""<article id="contents" class="cover">
        <div class="hero"><div class="eyebrow">ARDORA &nbsp; / &nbsp; MARITIME NETWORK SIMULATOR</div>
        <h1>Four places at sea</h1>
        <p>When does a message count as delivered?<br>Follow the packet exchanges in four maritime experiments.</p>
        <a href="#reading">How to read a capture &nbsp; → &nbsp; 02</a></div>
        <div class="cards">{cards}</div>
        {footer('Print pages 3–6 for the four comparisons.', f'<a href="{GUIDE}">Open the online guide and replay →</a>')}
        </article>"""


def reading(places):
    rows = ""
    for key, p in places.items():
        jumps = " &nbsp; ".join(f'<a href="#{Path(r["capture"]).stem}">#{r["nextEvent"]}</a>' for r in p["events"])
        rows += f'<tr><td><a href="#{key}">{p["name"]}</a></td><td>{jumps}</td></tr>'
    return f"""<article class="reading" id="reading">
        {header("Reader’s guide", "Run 0")}
        <h2>How to read a Qtenv capture</h2>
        <div class="columns"><div>
        <p class="lead">Each screen pauses just <strong>before</strong> the numbered event. At Monterey,
        a burst reaches the camera’s modem at <a href="#canyon-19">#19</a>. Only
        <a href="#canyon-35">#35</a> takes the alert to the camera application.</p>
        <h3>01 &nbsp; Run the experiment</h3>
        <p>From a built ARDORA checkout, run <code>source ./setenv</code>, then
        <code>cd showcases/field</code>. Use the command on the comparison page.
        In the lower log select <strong>Message/Packet Traffic</strong>.</p>
        <h3>02 &nbsp; Stop before the event</h3>
        <p>Press <strong>Ctrl+F5</strong> for <strong>Run Until</strong>, choose <strong>Fast (rare updates)</strong>
        and enter the event number. Check <strong>Next</strong>, the time and the module. Select the
        <strong>+0s</strong> marker to inspect the packet on the left.</p>
        <h3>03 &nbsp; Follow the right copy</h3>
        <p>Rows with the same <strong>Sender Event#</strong> can come from one transmission.
        Match the receiver and address, then check the application event or delivery counter.</p></div>
        <div><h3>Jump to a packet</h3><table><thead><tr><th>Comparison</th>
        <th>Next event in Qtenv</th></tr></thead><tbody>{rows}</tbody></table>
        <p>Start a new run for Golden Gate <a href="#gate-11886">#11886</a> with <code>-c Unconfirmed</code>.
        Event numbers belong to a specific configuration and run.</p>
        <p>Zoom in to inspect the packet fields. Select a screenshot to open the full image online.</p>
        <h3>Check all twelve runs</h3>
        <p>From the ARDORA root with the release environment loaded, compare the simulation results
        with the offline replay.</p>
        <pre>python3 showcases/field/replay.py --check</pre>
        <p class="note">These captures use OMNeT++ 6.5.0 and INET 4.8.0. If event numbers change,
        match the time, message and receiving module. The maps are unsuitable for navigation.</p></div></div>
        {footer(f'<a href="{SITE}install.html">Installation instructions</a>', '<a href="#canyon">First comparison →</a>')}
        </article>"""


def comparison(key, p):
    cfg = p["events"][0]["configuration"]
    options = "-i data " if key == "gate" else ""
    return f"""<article class="comparison" id="{key}">
        {header(p['name'], p['region'])}
        <h2>{p['title']}</h2>
        <div class="columns"><div><img src="{key}.jpg" alt="{p['name']} replay">
        <p class="map-key">{p['map']}</p>
        <h3>Try it</h3><p>{p['try_it']}</p></div>
        <div><p class="lead">{p['lead']}</p><p>{p['result']}</p>
        {p['table']}<p class="note">{p['source']}</p>
        <p class="sources">{p['sources']}</p></div></div>
        <pre>ardora --release -u Qtenv {options}-f {key}.ini -c {cfg} -r 0</pre>
        {footer(f'<a href="{GUIDE}{key}.html">Watch the replay online</a>',
                f'<a class="page" href="#{p["first"]}">Follow the packet</a>')}
        </article>"""


def capture(key, p, row, following):
    name = row["capture"]
    stem = Path(name).stem
    title, comment = STOPS[stem]
    alt, caption = p["figures"][name]
    if f'#{row["nextEvent"]} ·' not in caption:
        raise ValueError(f"Event index and caption disagree for {name}")
    back = f'<a href="#{key}">← {p["name"]} comparison</a> &nbsp; / &nbsp; <a href="#reading">Event index</a>'
    return f"""<article class="capture" id="{stem}">
        {header(p['name'], row['configuration'] + '  ·  Run ' + row['run'])}
        <h2>{title}</h2>
        <div class="details"><b>#{row['nextEvent']}</b><span>{row['timeSeconds']} s</span>
        <span>{escape(row['message'])}</span><code>{escape(row['receivingModule'])}</code></div>
        <div class="trace">
        <a href="{SITE}_images/{name}"><img src="qtenv/{name}" alt="{escape(alt)}"></a>
        <aside>{caption}<h3>What to check</h3><p>{comment}</p></aside></div>
        {footer(back, following)}
        </article>"""


def build():
    with (DOC / "qtenv/events.csv").open(newline="", encoding="utf-8") as stream:
        events = list(csv.DictReader(stream))
    if [Path(r["capture"]).stem for r in events] != list(STOPS):
        raise ValueError("Check the guide’s packet sequence against qtenv/events.csv")
    # WeasyPrint can still produce a PDF if an image or the stylesheet is missing.
    for path in [DOC / "guide.css", HERE / "data/canyon.jpg",
                 *(DOC / f"{key}.jpg" for key in PLACES),
                 *(DOC / "qtenv" / r["capture"] for r in events)]:
        if not path.is_file():
            raise FileNotFoundError(path)

    places = {}
    for key, summary in PLACES.items():
        rows = [r for r in events if r["ini"] == key + ".ini"]
        place = {**summary, **chapter(key), "events": rows, "first": Path(rows[0]["capture"]).stem}
        if list(place["figures"]) != [r["capture"] for r in rows]:
            raise ValueError(f"Capture order differs between {key}.rst and events.csv")
        places[key] = place

    pages = [cover(places), reading(places)]
    pages.extend(comparison(k, p) for k, p in places.items())
    for i, row in enumerate(events):
        key = Path(row["ini"]).stem
        following = '<a href="#contents">Back to contents</a>'
        if i + 1 < len(events):
            nxt = events[i + 1]
            dest = Path(nxt["capture"]).stem
            label = "#" + nxt["nextEvent"] if nxt["ini"] == row["ini"] else places[Path(nxt["ini"]).stem]["name"]
            following = f'<a href="#{dest}">Next &nbsp; {label} →</a>'
        pages.append(capture(key, places[key], row, following))

    html = f"""<!doctype html><html lang="en"><meta charset="utf-8">
        <title>Four places at sea · ARDORA illustrated guide</title>
        <meta name="author" content="ARDORA"><link rel="stylesheet" href="guide.css">
        <body>{''.join(pages)}</body></html>"""
    document = HTML(string=html, base_url=DOC.as_uri() + "/").render()
    if len(document.pages) != len(pages):
        raise ValueError(f"Expected {len(pages)} sheets, got {len(document.pages)}")
    document.write_pdf(HERE / "Four-places-at-sea.pdf", pdf_tags=True)


if __name__ == "__main__":
    build()
