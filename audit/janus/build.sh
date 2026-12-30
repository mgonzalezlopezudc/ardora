#!/bin/bash
set -eu
here=$(cd "$(dirname "$0")" && pwd)
cd "$1"
cp "$here/Study.cc" .
# Count intact preambles at the decoder input in an isolated receiver copy.
sed -e '1i int acquired = 0;' -e 's/JanusReceiver/ObservedReceiver/g' \
    -e '/auto bytes = janus::correctJanusFrame(bins);/i\        if (rx->getTransmission()->getPacket()->isName("target") \&\& std::find(bins.begin(), bins.begin() + 32, 255) == bins.begin() + 32) ++::acquired;' \
    "$ARDORA_ROOT/src/ardora/physicallayer/wireless/janus/JanusReceiver.cc" > ObservedReceiver.cc
grep -q '++::acquired' ObservedReceiver.cc
opp_makemake -f --make-so -o probe -I"$ARDORA_ROOT/src" -I"$INET_ROOT/src" -DINET_IMPORT -lssl -lcrypto
python3 "$ARDORA_ROOT/tests/ardora_jobs.py" make MODE=release
