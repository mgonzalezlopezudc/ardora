# SPDX-License-Identifier: LGPL-3.0-or-later
"""Package the reference inputs and the standard-library replay."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[2]
SUPPORT = """
audit/reference/README.md
audit/reference/dataset.json
audit/reference/replay.py
audit/ocean/deployment/README.md
audit/ocean/deployment/acoustic-forecast.png
audit/ocean/deployment/acoustic_forecast.py
audit/ocean/heldout/asuna.py
audit/coexistence/overlap/README.md
audit/ocean/xiii/README.md
audit/ocean/xiii/recovery.png
tests/maritime/execution.py
tests/maritime/evidence.py
tests/maritime/maritime.py
tests/maritime/research.py
tests/maritime/paired_campaign.py
showcases/vdes/feedback/analyze.py
showcases/vdes/feedback/overlap.py
showcases/observatoryviii/decisions.py
showcases/observatoryix/run.py
showcases/observatoryxi/model.py
showcases/observatoryxii/run.py
showcases/observatoryxiii/run.py
showcases/observatoryxiii/study.py
examples/maritimegateway/scripts/observation_freshness.py
""".split()


def package(output):
    manifest = json.loads(Path(__file__).with_name("dataset.json").read_text())
    paths = SUPPORT + [entry["path"] for entry in manifest["files"]]
    with tempfile.TemporaryDirectory() as work:
        archive = Path(work) / "dataset.zip"
        with ZipFile(archive, "x") as bundle:
            for path in sorted(paths):
                bundle.writestr(ZipInfo(path), (ROOT / path).read_bytes())
        with ZipFile(archive) as bundle:
            bundle.extractall(work)
        subprocess.run([sys.executable, "-S", "audit/reference/replay.py"], cwd=work, check=True)
        with output.open("xb") as stream:
            stream.write(archive.read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    package(parser.parse_args().output)
