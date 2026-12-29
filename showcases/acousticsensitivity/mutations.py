# SPDX-License-Identifier: LGPL-3.0-or-later
"""Challenge native receiver checks on altered copies of an existing campaign."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from check_native import check_run, require


def vector_id(lines, module, signal):
    index, = [line.split()[1] for line in lines if line.startswith("vector ")
              and line.split()[2:4] == ["JanusLink." + module, signal + ":vector"]]
    return index


def challenge(directory):
    runs = {r["config"]: directory / r["directory"]
            for r in json.loads((directory / "results.json").read_text())}
    vectors = {}
    for case in ("Direct", "Weak", "BelowSensitivity", "LowerThreshold"):
        check_run(runs[case], case)
        path, = runs[case].glob("*.vec")
        vectors[case] = path.read_text().splitlines()

    def reject(case, changed, reason):
        require(changed != vectors[case], "mutation did not change the trace")
        with TemporaryDirectory() as work:
            folder = Path(work)
            (folder / "test.vec").write_text("\n".join(changed) + "\n")
            scalar, = runs[case].glob("*.sca")
            (folder / "test.sca").write_bytes(scalar.read_bytes())
            try:
                check_run(folder, case)
            except ValueError as exc:
                require(reason in str(exc), f"unexpected rejection: {exc}")
                print(f"Rejected {case} mutation ({reason})")
                return
            raise ValueError(f"{case} accepted mutation ({reason})")

    # Keep transmitter observations, timestamps and IDs intact. Substitute
    # either observable independently so the other cannot mask a weak check.
    for module, name in (("measurement", "meanSnir"), ("destination.radio", "packetErrorRate")):
        direct = vector_id(vectors["Direct"], module, name)
        weak = vector_id(vectors["Weak"], module, name)
        values = iter(line.split()[3] for line in vectors["Direct"] if line.startswith(direct + "\t"))
        changed = [line.rsplit("\t", 1)[0] + "\t" + next(values) if line.startswith(weak + "\t")
                   else line for line in vectors["Weak"]]
        reject("Weak", changed, name)

    quiet = vectors["BelowSensitivity"]
    for module, signal in (("measurement", "meanSnir"), ("destination.radio", "packetErrorRate"),
                           ("measurement", "decoded")):
        index = vector_id(quiet, module, signal)
        reject("BelowSensitivity", [line for line in quiet if not line.startswith(f"vector {index} ")],
               f"missing {module}.{signal}")
    idle = vector_id(quiet, "destination.radio", "receptionState")
    reject("BelowSensitivity", [line for line in quiet if not line.startswith(idle + "\t")],
           "expected idle receiver")
    listening = vectors["LowerThreshold"]
    state = vector_id(listening, "destination.radio", "receptionState")
    reject("LowerThreshold", [line for line in listening
                              if not (line.startswith(state + "\t") and line.endswith("\t3"))],
           "arrival starts")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    challenge(parser.parse_args().directory)
