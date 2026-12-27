#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [[ -n ${REPLAY_EXISTING_FRAMES:-} ]]; then
    work=$REPLAY_EXISTING_FRAMES
else
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    export QT_QPA_PLATFORM=offscreen REPLAY_CAPTURE_DIR="$work"
    "$here/open.sh" "${1:-$here/../../../../audit/ocean/vii/trace.csv}"
fi
cp "$work/frame-000.png" "$here/acoustic.png"
cp "$work/frame-034.png" "$here/optical.png"
cp "$work/frame-051.png" "$here/magnetic.png"
# Captions narrate the view without adding an audio track.
ffmpeg -v error -y -framerate 2 -i "$work/frame-%03d.png" -vf "pad=ceil(iw/2)*2:ceil((ih+70)/2)*2:0:0:white,drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:fontsize=19:fontcolor=black:x=24:y=h-45:text='Day 100 - one recorded 20-minute slot per frame':enable='lt(t,8)',drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:fontsize=19:fontcolor=black:x=24:y=h-45:text='The selected sensor changes as recorded handoffs occur':enable='between(t,8,16)',drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:fontsize=19:fontcolor=black:x=24:y=h-45:text='The environmental patch crosses the sector in three slots':enable='between(t,16,25.5)',drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:fontsize=19:fontcolor=black:x=24:y=h-45:text='Acoustic, optical and magnetic bearers appear in the trace':enable='between(t,25.5,29)',drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:fontsize=19:fontcolor=black:x=24:y=h-45:text='Receipts may refer to a previously queued observation':enable='gte(t,29)'" -c:v libx264 -pix_fmt yuv420p -r 12 -movflags +faststart "$here/replay.mp4"
