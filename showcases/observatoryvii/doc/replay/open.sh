#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
trace=${1:-"$root/audit/ocean/vii/trace.csv"}
events=${2:-"$root/audit/ocean/vii/reference-events.csv"}
[[ -f $events ]] || { echo "Missing reference events: $events" >&2; exit 1; }
[[ -f $trace ]] || { echo "Missing replay trace: $trace" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
omnet=${OMNETPP_ROOT:-$(dirname "$(dirname "$(command -v opp_run)")")}
c++ -shared -fPIC -std=c++17 -I"$omnet/include" "$here/Replay.cc" -o "$work/libReplay.so" $(pkg-config --libs --cflags Qt6Widgets)
cp "$here/Replay.ned.in" "$work/Replay.ned"
cp "$trace" "$work/trace.csv"
cp "$events" "$work/events.csv"
mkdir "$work/home"
export HOME="$work/home" QT_STYLE_OVERRIDE=Fusion QT_FONT_DPI=96 QT_SCALE_FACTOR=1
printf '[General]\napplication-style=Fusion\napplication-reset-palette=true\n' >"$HOME/.qtenvrc"
printf '[General]\nnetwork = ObservatoryReplay\nqtenv-default-config = General\nqtenv-default-run = 0\n' >"$work/omnetpp.ini"
cd "$work"
"$omnet/bin/opp_run" -l ./Replay -n . -u Qtenv
