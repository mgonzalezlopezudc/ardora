# Coupled environment and fleet sensitivity

This standalone Python 3 study explores U113–U116 with deterministic synthetic inputs. It is not the annual campaign or a native ARDORA simulation. [Results, model equations, evidence screen and limits](../../../audit/ocean/viii/operations/README.md) describe what the experiment can establish.

From the repository root, use a fresh path:

```sh
python3 -m unittest discover -s showcases/observatoryviii/operations -v
python3 showcases/observatoryvii/channel/test_calibrate.py
python3 showcases/observatoryviii/operations/study.py /var/tmp/ard8-ops-new
cmp /var/tmp/ard8-ops-new/results.json audit/ocean/viii/operations/results.json
cmp /var/tmp/ard8-ops-new/summary.csv audit/ocean/viii/operations/summary.csv
cmp /var/tmp/ard8-ops-new/docking.json audit/ocean/viii/operations/docking.json
cmp /var/tmp/ard8-ops-new/manifest.json audit/ocean/viii/operations/manifest.json
```

The result file retains every offered task, assignment, interrupted task, movement total, link attempt, service visit and charging increment. The manifest hashes the study source. The ingestion tests reuse VII's IV gate with synthetic files and add medium-specific context checks; they do not calibrate the fleet model or establish that a real data collection qualifies.
