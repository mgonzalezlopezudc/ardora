#!/usr/bin/env bash
# Run in a separate exported source tree with the chosen library built.
set -eu
template=$(realpath "$(dirname "$0")/AisRanking.test.in")
mode=${MODE:-release}
cd "$1"
source ./setenv
cd tests/protocol/ais
work=$(mktemp -d "$PWD/.ranking.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
sed 's/@RUN@/0/' "$template" > AisRanking.test
opp_test gen -w . AisRanking.test
opp_makemake --deep --make-so -o probe -I.. -I"$ARDORA_ROOT/src" -I"$INET_ROOT/src" \
    -DINET_IMPORT -lssl -lcrypto
make MODE="$mode" O=.build
for i in {0..7}; do
    sed "s/@RUN@/$i/" "$template" > AisRanking.test
    rm -f AisRanking/test.err
    result=aligned
    if ! ARDORA_MODE="$mode" opp_test run -v -w . -p "$ARDORA_ROOT/bin/ardora" \
            -a -n . -l "$PWD/probe" -- AisRanking.test > run.log 2>&1; then
        if ! grep -Fq 'std::abs(elapsedSlots - std::round(elapsedSlots))' AisRanking/test.err; then
            cat run.log AisRanking/test.err >&2
            exit 1
        fi
        result=misaligned
    fi
    echo "$mode $i $result"
done
