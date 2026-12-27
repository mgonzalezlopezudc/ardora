#!/usr/bin/env bash
set -euo pipefail
if (( $# > 1 )) || [[ $# == 1 && $1 != --compare ]]; then
    echo "Usage: bash run.sh [--compare]" >&2
    exit 2
fi
: "${ARDORA_ROOT:?Source the ARDORA setenv first}"
: "${INET_ROOT:?Source the ARDORA setenv first}"
example="$ARDORA_ROOT/doc/src/development/access-example"
build=$(mktemp -d "${TMPDIR:-/tmp}/ardora-access-build.XXXXXX")
results=$(mktemp -d "${TMPDIR:-/tmp}/ardora-access-results.XXXXXX")
trap 'rm -rf "$build"' EXIT
cp "$example/AlternatingMac.cc" "$build/"
(
    cd "$build"
    opp_makemake -f --make-so -o BookAccess -I"$ARDORA_ROOT/src" -I"$INET_ROOT/src" -DINET_IMPORT -L"$ARDORA_ROOT/src" -lARDORA -L"$INET_ROOT/src" -lINET
    make MODE=release
)
folders="$ARDORA_ROOT/src:$ARDORA_ROOT/examples:$ARDORA_ROOT/showcases:$ARDORA_ROOT/tutorials:$ARDORA_ROOT/tests/validation:$example"
run_case() {
    local ini=$1 config=$2 run=$3 destination=$4
    ardora --release -u Cmdenv -l "$build/BookAccess" -n "$folders" \
        -f "$example/$ini" -c "$config" -r "$run" --result-dir="$results/$destination"
}
for config in Alternating ReferenceAloha ReferenceTdma; do
    run_case exercise.ini "$config" 0 "$config"
done
if [[ ${1:-} == --compare ]]; then
    for config in BothEven Slots Assigned; do
        for run in 0 1; do
            run_case comparison.ini "$config" "$run" "$config-$run"
        done
    done
fi
python3 "$example/verify.py" "$results" "$@"
printf '\nResults: %s\n' "$results"
