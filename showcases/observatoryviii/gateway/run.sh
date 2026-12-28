#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
: "${INET_ROOT:?Source ./setenv from the ARDORA root first}"
results=${1:?Supply a fresh output directory with enough free space}
mkdir -p "$results"
results=$(cd "$results" && pwd)
if [[ -n $(ls -A "$results") ]]; then echo "Output directory must be empty: $results" >&2; exit 1; fi
omnet=$(dirname "$(dirname "$(command -v opp_run)")")
g++ -std=c++17 -fPIC -shared -O2 -I"$omnet/include" -I"$INET_ROOT/src" -I"$root/src" \
    "$here/RetryAdapter.cc" -o "$results/libObservatoryRetry.so"
cd "$here"
for config in ProtectedLtp ProtectedLtpExpired ProtectedLtpWrongKey ProtectedTcp ProtectedTcpRestart FragmentTcp FragmentTcpExpired ReactiveTimeout ReactiveConfirmed ReactiveClosed; do
    mkdir "$results/$config"
    "$root/bin/ardora" --release -l "$results/ObservatoryRetry" -u Cmdenv -f omnetpp.ini \
        -c "$config" -r 0 --result-dir="$results/$config" >"$results/$config.log" 2>&1
done
python3 "$here/check.py" "$results"
printf 'Results: %s\n' "$results"
