#!/bin/sh
# SPDX-License-Identifier: LGPL-3.0-or-later
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
case ${1:-} in
    tcpcl) fixture="$root/tests/protocol/dtn/BundleTcpSession.test"
           last=17 ;;
    waypoint) fixture="$root/doc/project/evidence/protocol/bpv7/BundleWaypoint.test"
              last=8 ;;
    *) echo "Usage: sh run_contacts.sh tcpcl|waypoint" >&2; exit 2 ;;
esac
work=$(mktemp -d)
if [ "$1" = waypoint ]; then
    # The archived evidence predates the standalone ARDORA package.
    sed 's@inet/applications/dtn/@ardora/applications/dtn/@g; s/import inet\.applications\.dtn\./import ardora.applications.dtn./' \
        "$fixture" > "$work/BundleWaypoint.test"
    fixture="$work/BundleWaypoint.test"
fi
"$root/tests/prepare-experiment" release "$work" "$fixture"
cd "$work/$(basename "$fixture" .test)"
echo "Experiment directory: $PWD"
"$root/bin/ardora" --release -l "$work/probe" -u Cmdenv -n . -f omnetpp.ini -r "0..$last"
# The published comparison uses only the first 18 TCPCL cases.
python3 - "$fixture" "$last" <<'PY'
from pathlib import Path
import re
import sys

lines = iter(Path(sys.argv[1]).read_text().splitlines())
cases = set(range(int(sys.argv[2]) + 1))
checked = set()
for line in lines:
    match = re.fullmatch(r"%contains(-regex)?: (case-(\d+)\.sca)", line)
    if not match:
        continue
    regex, name, number = match.groups()
    expected = next(lines)
    if int(number) in cases:
        contents = Path(name).read_text()
        if not (re.search(expected, contents) if regex else expected in contents.splitlines()):
            sys.exit(f"Mismatch in {name}: {expected}")
        checked.add(int(number))
if checked != cases:
    sys.exit(f"Missing scalar checks for cases {sorted(cases - checked)}")
PY
grep -E ' (sentSegments|acknowledged|delivered|idleTimeouts|expired|refusedSize|reassembledDelivered) ' case-*.sca
