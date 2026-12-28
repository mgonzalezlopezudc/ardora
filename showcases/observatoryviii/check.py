# SPDX-License-Identifier: LGPL-3.0-or-later
"""Boundary and failure controls run in both CI build modes."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from decisions import check, decide, evaluate, read_evidence
from reference import HERE, ROOT, digest, read
from verify_warnings import verify


def detections():
    def reported(stream, rule="adaptive"):
        return list(decide([(m,i,t,1) for m,i,t in stream],rule))
    check(not reported([(3,7,0),(3,8,0)],"pair"),"row wrap")
    check(not reported([(3,1,0),(3,1,0)],"pair"),"duplicate witness")
    check(not reported([(3,0,0),(3,64,0)],"pair"),"sector wrap")
    check(reported([(3,1,0),(40,2,1)],"pair"),"40 minute boundary")
    check(not reported([(3,1,0),(41,2,1)],"pair"),"expired evidence")
    pair=[(3,1,0),(3,2,0),(23,1,1),(23,2,1)]
    check(not reported(pair,"triple") and reported(pair)[0][:2]==(23,"persistent"),
          "persistent narrow plume")
    check(not reported(pair[:3]),"two persistent sites required")
    check(not reported(pair[:2]+[(43,1,1),(43,2,1)]),"expired prior evidence")
    triple=[(3,i,0) for i in (17,18,25)]
    check(len(reported(triple+[(122,i,5) for i in (17,18,25)]))==1,"cooldown")
    check(len(reported(triple+[(123,i,6) for i in (17,18,25)]))==2,"cooldown equality")
    summary,hits,_ = evaluate([(0,0,0)],"normal",[(m,i,t,1) for m,i,t in triple],"local","adaptive")
    check(hits=={0:3} and summary["unmatched"]==0,"footprint scoring")
    with tempfile.TemporaryDirectory() as folder:
        path=Path(folder)/"high.csv"
        header="endpoint,minute,site,tick,route,traffic\n"
        records="local,3,7,0,1,0\ngateway,4,7,0,1,0\n"
        for tail in ("shore,6,7,0,1,0\n","shore,5,8,0,1,0\n","local,3,7,0,1,0\n"):
            path.write_text(header+records+tail)
            try:
                read_evidence(path,1440)
            except ValueError:
                continue
            raise ValueError("invalid evidence accepted")


def main(out):
    manifest=json.loads((out/"manifest.json").read_text())
    for name,value in manifest["sources"].items():
        check(digest(ROOT/name)==value,"source drift")
    check(digest(out/"campaign")==manifest["binary"],"binary changed")
    subprocess.run(["c++","-std=c++17","-Wall","-Wextra","-Werror",*manifest["flags"],
                    "-I",ROOT/"src",HERE/"controls.cc","-o",out/"controls"],check=True)
    subprocess.run([out/"controls"],check=True)
    detections()
    subprocess.run([sys.executable,HERE/"test_verify_warnings.py"],check=True)
    runs=read(out/"runs.csv")
    check([r["mode"] for r in runs]==["clear","blackout","rescue"] and
          len({r["calendar"] for r in runs})==1,"unmatched short study")
    check(int(runs[2]["rescue"])>0 and int(runs[1]["rescue"])==0,"satellite controls")
    check(int(runs[2]["duplicates"])>0 and int(runs[2]["relaySuccess"])>0,"relay controls")
    scores = read(out/"scores.csv")
    for run in runs:
        mode = run["mode"]
        replay = verify(out/f"899-normal-{mode}",3)
        for point,(hits,unmatched) in replay.items():
            row, = (r for r in scores if r["mode"]==mode and r["point"]==point and r["rule"]=="adaptive")
            check(int(row["hits"])==len(hits) and int(row["unmatched"])==unmatched,
                  "independent replay disagreement")
    results = [int(r["hits"]) for r in scores
               if r["point"]=="shore" and r["rule"]=="adaptive"]
    check(results==[3,1,3],f"short shore hits {results}")
    print("Detection, identity and transport controls passed")


if __name__=="__main__":
    main(Path(sys.argv[1]).resolve())
