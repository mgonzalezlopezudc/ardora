#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-3.0-or-later
# Open one archived slot in an isolated Qtenv profile.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
slot=${1:-11}
[[ $slot =~ ^(0|[1-9][0-9]{0,2})$ ]] && ((slot < 144)) || { echo "Choose a slot from 0 to 143" >&2; exit 2; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
omnet=$(dirname "$(dirname "$(command -v opp_run)")")
c++ -shared -fPIC -std=c++17 -I"$omnet/include" "$here/Snapshot.cc" \
    -o "$work/libSnapshot.so" $(pkg-config --libs --cflags Qt6Widgets)
cp "$here/FleetReplay.ned.in" "$work/FleetReplay.ned"
cp "$root"/audit/ocean/v/{track,timeline}.csv "$work/"
cd "$work"
mkdir home
export HOME="$work/home" QT_STYLE_OVERRIDE=Fusion QT_FONT_DPI=96 QT_SCALE_FACTOR=1
printf '[General]\napplication-style=Fusion\napplication-reset-palette=true\n' >"$HOME/.qtenvrc"
printf '[General]\nnetwork = FleetReplay\nqtenv-default-config = General\nqtenv-default-run = 0\n*.archive.slot = %s\n' "$slot" >omnetpp.ini
opp_run -l ./Snapshot -n . -u Qtenv -c General -r 0
