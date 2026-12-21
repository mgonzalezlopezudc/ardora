#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Export all 5 OMNeT++ PNG size variants (_vs, _s, default, _l, _vl) and Style C SVGs.

Directory layout:
  images/ardora/masters/*.png     -> images/ardora/detailed/<name>[_<sz>].png  (Style C: Detailed 3D, Qtenv default)
                                  -> images/ardora/svg/<name>.svg              (Option A PNG-backed SVG)
  images/ardora/svg/vector/*.svg  -> images/ardora/vector/<name>[_<sz>].png    (Style A: Vector 3D)
  images/ardora/svg/flat/*.svg    -> images/ardora/flat/<name>[_<sz>].png      (Style B: Flat)
  images/ardora/svg/block/*.svg   -> images/ardora/block/<name>[_<sz>].png     (Internal & infra blocks)
"""

import base64
import io
import shutil
import subprocess
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
SVG_ROOT = HERE / "svg"
MASTERS_ROOT = HERE / "masters"

# OMNeT++/INET-aligned block scale (40x40 default, matching INET block/*)
BLOCK_SIZES = {
    "vs": 16,
    "s": 24,
    "": 40,
    "l": 60,
    "vl": 100,
}

# Physical node scale multipliers (vs bumped slightly vs 0.40 so vessel beams stay legible)
NODE_SCALES = {
    "vs": 0.45,
    "s": 0.65,
    "": 1.00,
    "l": 1.50,
    "vl": 2.40,
}

# Optical-area balanced normal (1.0x) target bounding box (max_w, max_h) per physical object.
# All 3 physical node styles (detailed, vector, flat) fit within the exact same optical box
# so switching styles live in Qtenv keeps identical visual hierarchy and layout balance.
NODE_BOXES = {
    # Large surface vessels
    "cargo": (68, 32),
    "tanker": (68, 32),
    "passenger": (68, 32),
    # Medium vessels & AUVs
    "research_vessel": (64, 32),
    "patrol_boat": (64, 32),
    "fishing": (64, 32),
    "recreational": (64, 32),
    "sailboat": (64, 32),
    "auv": (64, 30),
    # Wider / stubbier vessels & satellites
    "ferry": (60, 34),
    "tug": (60, 34),
    "asv": (58, 34),
    "satellite": (64, 38),
    "satellite_cube": (64, 38),
    "auv_glider": (60, 48),
    # Compact isometric nodes
    "shore": (52, 52),
    "bridge": (54, 42),
    "relay": (50, 52),
    "sensor": (48, 54),
    "dtn_server": (50, 52),
    "ground_station": (52, 54),
    "rov": (54, 50),
    "seabed_lander": (50, 54),
    "underwater_dock": (56, 50),
    "oil_platform": (52, 54),
    "wave_glider": (54, 50),
    # Slender / tall vertical nodes
    "buoy": (42, 56),
    "buoy_spar": (42, 56),
    "coaststation": (44, 56),
    "anchor": (46, 54),
    "gateway_tower": (44, 56),
    "acoustic_modem": (46, 54),
    "lighthouse": (36, 58),
}


def render_svg_highres(svg_path: Path, max_dim: int = 384) -> Image.Image:
    if shutil.which("rsvg-convert"):
        res = subprocess.run(
            ["rsvg-convert", "--keep-aspect-ratio", "-w", str(max_dim), "-h", str(max_dim), str(svg_path)],
            capture_output=True,
            check=True,
        )
        return Image.open(io.BytesIO(res.stdout)).convert("RGBA")
    import cairosvg
    png_bytes = cairosvg.svg2png(url=str(svg_path), output_width=max_dim, output_height=max_dim)
    return Image.open(io.BytesIO(png_bytes)).convert("RGBA")


def trim_alpha(img: Image.Image, threshold: int = 6) -> Image.Image:
    alpha = img.getchannel("A")
    bbox = alpha.point(lambda p: 255 if p > threshold else 0).getbbox()
    if not bbox:
        return img
    return img.crop(bbox)


def save_node_variants(base: str, hi: Image.Image, dst_dir: Path):
    if base not in NODE_BOXES:
        raise ValueError(f"Unknown node icon {base!r}")
    max_w, max_h = NODE_BOXES[base]
    w0, h0 = hi.size
    fit = min(max_w / w0, max_h / h0)
    norm_w, norm_h = w0 * fit, h0 * fit
    for suffix, mult in NODE_SCALES.items():
        tw = max(8, round(norm_w * mult))
        th = max(8, round(norm_h * mult))
        out_name = f"{base}_{suffix}.png" if suffix else f"{base}.png"
        hi.resize((tw, th), Image.Resampling.LANCZOS).save(dst_dir / out_name, optimize=True)


def export_detailed():
    dst_dir = HERE / "detailed"
    dst_dir.mkdir(parents=True, exist_ok=True)
    SVG_ROOT.mkdir(parents=True, exist_ok=True)
    masters = sorted(MASTERS_ROOT.glob("*.png"))
    for png in masters:
        base = png.stem
        hi = trim_alpha(Image.open(png).convert("RGBA"))
        save_node_variants(base, hi, dst_dir)
        # Write Option A PNG-backed SVG (capped at 128px max dimension for compact ~15-35 KB SVGs)
        svg_im = hi
        if max(svg_im.size) > 128:
            sc = 128 / max(svg_im.size)
            svg_im = svg_im.resize((max(1, round(svg_im.width * sc)), max(1, round(svg_im.height * sc))), Image.Resampling.LANCZOS)
        buf = io.BytesIO()
        svg_im.save(buf, format="PNG", optimize=True)
        b64 = base64.b64encode(buf.getvalue()).decode("ascii")
        sw, sh = svg_im.size
        svg_text = (
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {sw} {sh}" width="{sw}" height="{sh}">\n'
            f'  <image width="{sw}" height="{sh}" preserveAspectRatio="xMidYMid meet" '
            f'href="data:image/png;base64,{b64}"/>\n'
            f'</svg>\n'
        )
        (SVG_ROOT / f"{base}.svg").write_text(svg_text, encoding="utf-8")
    return len(masters)


def export_vector_nodes(src_dir: Path, dst_dir: Path):
    dst_dir.mkdir(parents=True, exist_ok=True)
    svgs = sorted(src_dir.glob("*.svg"))
    for svg in svgs:
        hi = trim_alpha(render_svg_highres(svg, max_dim=384))
        save_node_variants(svg.stem, hi, dst_dir)
    return len(svgs)


def export_blocks():
    src_dir = SVG_ROOT / "block"
    dst_dir = HERE / "block"
    dst_dir.mkdir(parents=True, exist_ok=True)
    svgs = sorted(src_dir.glob("*.svg"))
    for svg in svgs:
        hi = render_svg_highres(svg, max_dim=256)
        for suffix, px in BLOCK_SIZES.items():
            out_name = f"{svg.stem}_{suffix}.png" if suffix else f"{svg.stem}.png"
            hi.resize((px, px), Image.Resampling.LANCZOS).save(dst_dir / out_name, optimize=True)
    return len(svgs)


def main():
    n_det = export_detailed()
    n_vec = export_vector_nodes(SVG_ROOT / "vector", HERE / "vector")
    n_flat = export_vector_nodes(SVG_ROOT / "flat", HERE / "flat")
    n_block = export_blocks()
    total = (n_det + n_vec + n_flat + n_block) * 5
    print(f"Exported {n_det} detailed 3D, {n_vec} vector 3D, {n_flat} flat, {n_block} blocks ({total} PNGs)")


if __name__ == "__main__":
    main()
