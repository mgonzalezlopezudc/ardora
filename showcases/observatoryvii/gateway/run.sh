#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
# Keep all simulator outputs together for inspection; do not overwrite workspace data.
results=${1:-$(mktemp -d)}
mkdir -p "$results"
results=$(cd "$results" && pwd)
cd "$here"
for config in AcousticSequence AcousticMissed SatelliteRescue SatelliteClosed; do
    "$root/bin/ardora" --release -u Cmdenv -f omnetpp.ini -c "$config" --result-dir="$results" >"$results/$config.log" 2>&1
done
python3 "$here/check.py" "$results"
printf 'Results: %s\n' "$results"
