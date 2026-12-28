#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
frames=$(mktemp -d)
trap 'rm -rf "$frames"' EXIT
QT_QPA_PLATFORM=offscreen REPLAY_CAPTURE_DIR="$frames" "$here/open.sh"
cp "$frames/frame-040.png" "$here/collection.png"
cp "$frames/frame-065.png" "$here/confirmation.png"
cp "$frames/frame-100.png" "$here/delivery.png"
ffmpeg -v error -y -framerate 5 -i "$frames/frame-%03d.png" -threads 2 \
    -vf "pad=ceil(iw/2)*2:ceil(ih/2)*2:0:0:white" -c:v libx264 -pix_fmt yuv420p \
    -movflags +faststart -r 15 "$here/replay.mp4"
