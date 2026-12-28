#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Record the offline replay's guided tour without relying on wall-clock playback."""

from pathlib import Path
import subprocess

from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parent
FPS = 12


def main():
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        page = browser.new_page(viewport={"width": 1280, "height": 720})
        page.goto((HERE / "replay.html").as_uri())
        page.wait_for_function('document.getElementById("depth").textContent')
        # Give the chart the space occupied by playback controls in the browser.
        page.add_style_tag(content="""
            body {grid-template-rows:58px minmax(0,1fr) 152px 0 auto}
            nav, #jumps, #help, #layers, #divider {display:none}
            #story {min-height:245px}
            #readings {justify-content:start; padding-top:34px}
            #note {margin-top:24px}
            .metric {padding-bottom:18px}
            td, th {padding:12px 0}
        """)
        seconds = page.evaluate("tour.at(-1)[0]")
        command = ["ffmpeg", "-v", "error", "-y", "-f", "image2pipe", "-framerate", str(FPS),
                   "-i", "-", "-c:v", "libx264", "-threads", "3", "-pix_fmt", "yuv420p",
                   "-crf", "18", "-movflags", "+faststart", str(HERE / "doc/departure.mp4")]
        with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
            for frame in range(FPS * seconds):
                # Reveal the depth grid as the ship leaves the quay.
                page.evaluate("""s => {
                    split = 1 - .74 * clamp((s-1)/3,0,1);
                    document.querySelector(".legend").hidden = split === 1;
                    seek(interpolate(s));
                }""", frame / FPS)
                encoder.stdin.write(page.screenshot(type="jpeg", quality=96))
                if frame % (FPS * 5) == 0:
                    print(f"{frame // FPS} / {seconds} s", flush=True)
        if encoder.returncode:
            raise SystemExit(encoder.returncode)
        browser.close()


if __name__ == "__main__":
    main()
