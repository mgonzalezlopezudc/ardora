# SPDX-License-Identifier: LGPL-3.0-or-later
"""Render deadline attainment for every native workload and protocol."""
import csv
from pathlib import Path
import sys

folder = Path(sys.argv[1])
with (folder/"results.csv").open() as stream:
    rows = list(csv.DictReader(stream))
cases = dict(baseline="Baseline", load="Load", burst="Burst", nearfar="Near–far", moving="Moving", hidden="Hidden")
profiles = {"Aloha":"ALOHA", "Distance":"Distance", "Tone":"Tone", "Fama":"Slotted FAMA",
            "Tdma":"TDMA", "Rmac":"R-MAC", "Uwan":"UWAN"}
if len(rows)!=126:
    raise ValueError("expected 126 runs")
out = ['<svg xmlns="http://www.w3.org/2000/svg" width="950" height="526" viewBox="0 0 950 526">',
       '<rect width="950" height="526" fill="#f3f6f5"/>',
       '<g fill="#103944" font-family="DejaVu Sans,sans-serif" font-size="16">',
       '<text x="30" y="46" font-size="25" font-weight="bold">Which readings arrived within 30 seconds?</text>',
       '<text x="30" y="76">On-time deliveries / offered readings · three seeds pooled per cell</text>']
for j, label in enumerate(cases.values()):
    out.append(f'<text x="{238+j*122}" y="119" text-anchor="middle">{label}</text>')
for i,(profile,label) in enumerate(profiles.items()):
    y = 136+i*48
    out.append(f'<text x="30" y="{y+27}">{label}</text>')
    for j,case in enumerate(cases):
        group = [r for r in rows if r["profile"]==profile and r["case"]==case]
        if sorted(r["seed"] for r in group)!=["0","1","2"]:
            raise ValueError("incomplete seed set")
        n = sum(int(r["offered"]) for r in group)
        hits = sum(int(r["delivered_by_deadline"]) for r in group)
        x = 181+j*122
        color = ["#eadcd3","#d9eae5","#bee1d7","#95d6c6","#4ebaaa","#167166"][int(hits/n*5)]
        ink = "white" if hits==n else "#103944"
        out.append(f'<rect x="{x}" y="{y}" width="114" height="42" rx="4" fill="{color}"/>')
        out.append(f'<text x="{x+57}" y="{y+27}" fill="{ink}" text-anchor="middle">{hits} / {n}</text>')
out.append('<text x="30" y="499" font-size="14">Two sensors · one sink · 600 s horizon · overflow and unfinished work stay in the denominator</text></g></svg>')
(folder/"deadlines.svg").write_text("\n".join(out)+"\n")
