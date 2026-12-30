# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the frozen P9 reference. Split its four simultaneous outages for U101."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

VII = HERE.parent/"observatoryvii"
sys.path.insert(0,str(VII))
import analyze as previous

SEEDS = [2000+137*j for j in range(40)]


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def write(path, rows):
    with path.open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def build(out, src, debug=False):
    flags = ["-O0","-g","-D_GLIBCXX_ASSERTIONS"] if debug else ["-O3","-fno-math-errno"]
    cmd = ["c++","-std=c++17","-Wall","-Wextra","-Werror",*flags,"-I",ROOT/"src",src]
    subprocess.run([*cmd,"-o",out/"campaign"],check=True)
    deps = subprocess.check_output([*cmd,"-MM"],text=True).replace(chr(92)+"\n"," ").split()[1:]
    def name(p):
        return str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else p.name
    sources = {name(Path(x)):digest(Path(x)) for x in deps}
    manifest = dict(sources=sources, binary=digest(out/"campaign"), flags=flags,
                    compiler=subprocess.check_output(["c++","--version"],text=True).splitlines()[0])
    (out/"manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")


def intervention(out):
    # Pin every intervention to the archived source. The annual control always
    # compiles the original file directly, with no switch or extra instrumentation.
    src = VII/"campaign.cc"
    base = ROOT/"audit/ocean/vii"
    if digest(src) != json.loads((base/"manifest.json").read_text())["files"][str(src.relative_to(ROOT))]:
        raise ValueError("review disruption switches against the changed reference")
    text = src.read_text()
    edits = [
        ('bool stress = scenario=="storm", priority = policy>=5;',
         'int mask = std::stoi(scenario); bool stress = mask!=0, priority = policy>=5;'),
        ('disruption && sector%5', '(mask&4) && disruption && sector%5'),
        ('disruption && sector%4', '(mask&2) && disruption && sector%4'),
        ('backlog>640,disruption)', 'backlog>640,disruption && (mask&8))'),
        ('if (disruption) cap = 0;', 'bool closed = disruption && (mask&1); if (closed) cap = 0;'),
        ('&& !disruption)', '&& !closed)')]
    for old,new in edits:
        if text.count(old) != (2 if 'sector%4' in old else 1):
            raise ValueError(old)
        text = text.replace(old,new)
    path = out/"intervention.cc"
    path.write_text(text)
    return path


def score(out, case):
    seed, days, label = case
    folder = out/f"{seed}-{label}"
    folder.mkdir()
    data = subprocess.check_output([out/"campaign",str(seed),"9",str(days),"32","64",label,folder],text=True)
    row, = csv.DictReader(data.splitlines())
    if (row["scenario"],int(row["seed"]),int(row["days"]),row["policy"])!=(label,seed,days,"9"):
        raise ValueError("reference mismatch")
    previous.verify_totals(row)
    previous.reconstruct(folder,row)
    return dict(row,events=digest(folder/"events.csv"),flags=digest(folder/"high.csv"))


def run(out, annual, jobs):
    out.mkdir(parents=True)
    build(out, VII/"campaign.cc" if annual else intervention(out))
    cases = [(s,365,"control") for s in SEEDS] if annual else [(899,30,str(m)) for m in range(16)]
    with ThreadPoolExecutor(jobs) as pool:
        rows = list(pool.map(lambda c: score(out,c),cases))
    if not annual:
        archive = read(ROOT/"audit/ocean/vii/runs.csv")
        for idx,name in ((0,"control"),(15,"storm")):
            ref, = (r for r in archive if r["scenario"]==name)
            if dict(rows[idx],scenario=name)!=ref:
                raise ValueError(f"{name} diverged from VII")
        if len({r["events"] for r in rows})!=1:
            raise ValueError("storm masks changed event exposure")
        outcomes = []
        for mask in range(16):
            path = out/f"899-{mask}"
            hits = dict(tuple(map(int,x.split(","))) for x in (path/"hits.csv").read_text().splitlines())
            for line in (path/"events.csv").read_text().splitlines():
                day,t,s = map(int,line.split(","))
                outcomes.append(dict(mask=mask,day=day,slot=t%72,sector=s,
                                     inside=int(12<=t%72<36),minutes=20*hits[day] if day in hits else ""))
        write(out/"exposure.csv",outcomes)
    write(out/"reference.csv",rows)
    print("Verified",len(rows),"reference cases")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out",type=Path)
    parser.add_argument("--annual",action="store_true")
    add_jobs(parser)
    args=parser.parse_args()
    run(args.out.resolve(),args.annual,args.jobs)
