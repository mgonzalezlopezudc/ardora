#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
results=${1:-$(mktemp -d)}
mkdir -p "$results"
results=$(cd "$results" && pwd)
cd "$here"
"$root/bin/ardora" --release -u Cmdenv -f omnetpp.ini -c AcousticSecured -r 0 --result-dir="$results" >"$results/AcousticSecured.log" 2>&1
python3 "$here/check.py" "$results"
printf 'Results: %s\n' "$results"
