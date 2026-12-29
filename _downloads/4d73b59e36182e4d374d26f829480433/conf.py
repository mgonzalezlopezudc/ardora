"""Sphinx configuration for ARDORA."""
from pathlib import Path
from functools import cache
import re
import statistics

from docutils import nodes
from sphinx.util.docutils import SphinxRole
from sphinx.util.osutil import relative_uri
from sphinx.util import logging

project = "ARDORA"
extensions = ["myst_parser", "sphinx.ext.graphviz", "sphinxcontrib.video"]
include_patterns = ["index.rst", "install.md", "COMPATIBILITY.md", "doc/src/*.rst", "doc/src/**/*.rst",
                    "doc/project/guide/*.md", "doc/project/rule/*.md", "doc/project/design/*.md",
                    "doc/project/domain/*.md", "doc/project/requirement/*.md",
                    "showcases/**/*.rst", "tutorials/**/*.rst"]
html_theme = "furo"
templates_path = ["_templates"]
html_static_path = ["_static"]
html_css_files = ["ardora.css", "ardora-book.css", "instruments.css"]
html_js_files = ["ardora-ui.js", ("instruments.js", {"defer": "defer"})]
html_sidebars = {
    "**": [
        "sidebar/brand.html",
        "sidebar/scroll-start.html",
        "sidebar/navigation.html",
        "sidebar/scroll-end.html",
    ]
}
html_title = "ARDORA documentation"
html_logo = "../images/brand/ARDORA-wordmark-bioluminescence.svg"
html_favicon = "../images/brand/ARDORA-emblem.svg"
ardora_inline_svg = True
pygments_style = "friendly"
pygments_dark_style = "nord"
html_theme_options = {
    "sidebar_hide_name": True,
    "top_of_page_buttons": [],
    "light_css_variables": {"color-brand-primary": "#005F8A", "color-brand-content": "#007693"},
    "dark_css_variables": {"color-brand-primary": "#38D9F5", "color-brand-content": "#67E8F9"},
}
graphviz_output_format = "svg"


@cache
def ned_names():
    # Headless checks have no generated API pages. One file can declare several types.
    root = Path(__file__).resolve().parents[1]
    folders = (root / ".nedfolders").read_text().splitlines()
    declarations = re.compile(r"^\s*(?:simple|module|network|channel|moduleinterface|channelinterface)\s+(\w+)", re.M)
    return [name for folder in folders if folder.strip()
            for path in (root / folder.strip()).rglob("*.ned")
            for name in declarations.findall(path.read_text())]


class NedRole(SphinxRole):
    def run(self):
        if self.env.app.builder.name == "dummy":
            if ned_names().count(self.text) != 1:
                return [], [self.inliner.reporter.error(f"Cannot resolve NED type {self.text}", line=self.lineno)]
            return [nodes.literal(self.rawtext, self.text)], []
        matches = list((Path(self.env.app.outdir) / "ned").glob(f"ardora.*.{self.text}.html"))
        if len(matches) != 1:
            return [], [self.inliner.reporter.error(f"Cannot resolve NED type {self.text}", line=self.lineno)]
        uri = relative_uri(self.env.docname + ".html", "ned/" + matches[0].name)
        return [nodes.reference(self.rawtext, self.text, refuri=uri)], []


def check_ned_roles(app, doctree):
    # reStructuredText does not interpret roles nested inside bold or italic text.
    for node in doctree.findall(nodes.Text):
        if isinstance(node.parent, (nodes.literal, nodes.literal_block)):
            continue
        if re.search(r"(?::ned:|\{ned\})`\w+`", node.astext()):
            logging.getLogger(__name__).warning("Unrendered NED reference: %s", node.astext(), location=node.parent)


@cache
def _svg_metrics(svg_path):
    try:
        text = Path(svg_path).read_text(errors="ignore")
    except OSError:
        return None
    vb = re.search(r'<svg[^>]*\bviewBox=["\']\s*[\d.-]+\s+[\d.-]+\s+([\d.]+)\s+([\d.]+)', text)
    if not vb:
        return None
    vw, vh = float(vb.group(1)), float(vb.group(2))
    if vw <= 0 or vh <= 0:
        return None
    # Ignore reusable icon symbols, clip paths, patterns and defs when measuring figure labels.
    clean = re.sub(r"<(symbol|clipPath|pattern|defs)\b[^>]*>.*?</\1>", "", text, flags=re.DOTALL)
    sizes = []
    for val, unit in re.findall(r'font-size\s*[:=]\s*["\']?\s*([\d.]+)\s*(pt|px)?', clean, re.I):
        size = float(val)
        if size > 0:
            sizes.append(size * (4.0 / 3.0) if unit.lower() == "pt" else size)
    return vw, vh, sizes, clean.count("<text")


def svg_normalized_width(svg_path):
    """Preserve crisp 1:1 SVGs and gently normalize outliers near 13px median labels."""
    metrics = _svg_metrics(svg_path)
    if not metrics:
        return None
    vw, vh, sizes, ntext = metrics
    if vh > vw * 1.15:
        max_width = 640
    elif ntext < 12:
        max_width = 760
    else:
        max_width = 880
    if not sizes:
        # Path-outlined SVGs (no <text> font-size): keep near native width, capped.
        return f"{round(min(max(vw, 520), min(max_width, 840)))}px"
    median_fs = statistics.median(sizes)
    if median_fs <= 0:
        return None
    # SVGs authored at 1:1 book scale (12-14px median labels, subordinate to 15-16px prose)
    # render without scaling distortion.
    if 12.0 <= median_fs <= 14.0 and vw <= max_width:
        return f"{round(vw)}px"
    # Gently bring undersized legacy SVGs or oversized plots toward 13px median labels.
    raw_width = vw * (13.0 / median_fs)
    raw_width = max(vw * 0.75, min(vw * 1.20, raw_width))
    return f"{round(max(520, min(max_width, raw_width)))}px"


@cache
def svg_needs_light_surface(svg_path):
    """Return True if an SVG has a transparent canvas with dark text (needs light backing in Dark Mode)."""
    try:
        text = Path(svg_path).read_text(errors="ignore")
    except OSError:
        return False
    metrics = _svg_metrics(svg_path)
    vw, vh = (metrics[0], metrics[1]) if metrics else (None, None)
    # Ignore reusable icon symbols, clip paths, patterns and defs when checking the canvas.
    clean = re.sub(r"<(symbol|clipPath|pattern|defs)\b[^>]*>.*?</\1>", "", text, flags=re.DOTALL)
    has_bg = False
    for match in re.finditer(r"<rect\b[^>]*>", clean):
        tag = match.group(0)
        fill = re.search(r"fill\s*[:=]\s*[\"']?\s*([^\"';\s>]+)", tag, re.I)
        if not fill or fill.group(1).lower() in ("none", "transparent"):
            continue
        if re.search(r'fill-opacity\s*[:=]\s*["\']?\s*0(?:\.0+)?\b', tag):
            continue
        wm = re.search(r'\bwidth\s*=\s*["\']\s*([\d.]+%?)', tag)
        hm = re.search(r'\bheight\s*=\s*["\']\s*([\d.]+%?)', tag)
        if not wm or not hm:
            continue
        w_ok = (wm.group(1) == "100%") or (vw is not None and float(wm.group(1)) >= 0.9 * vw)
        h_ok = (hm.group(1) == "100%") or (vh is not None and float(hm.group(1)) >= 0.9 * vh)
        if w_ok and h_ok:
            has_bg = True
            break
    has_dark_text = bool(
        re.search(
            r'fill[:=]\s*["\']?\s*(?:#0c2d48|#103550|#12334c|#0d2538|#000|#111|#222|#333|#48657a|#4b6b82|#2856a1|#204a91|#00776f)',
            clean,
            re.I,
        )
    )
    return (not has_bg) and has_dark_text


def normalize_svg_figure_widths(app, doctree):
    """Scale SVG diagrams/plots so their text size harmonizes with body text."""
    docname = app.env.current_document.docname
    for node in doctree.findall(nodes.image):
        uri = node.get("uri", "")
        if not uri or "://" in uri or uri.startswith("data:") or not uri.lower().endswith(".svg"):
            continue
        if Path(uri).name.startswith("ARDORA-"):
            continue
        # Chapter panoramas use a few large labels and fill the reading column.
        if Path(uri).parent.parent.name == "chapter-art":
            node["classes"].append("chapter-art")
            node["width"] = "100%"
            continue
        _, full_path = app.env.relfn2path(uri, docname)
        if not Path(full_path).is_file():
            continue
        if svg_needs_light_surface(full_path) and "ardora-svg-light-surface" not in node.get("classes", []):
            node["classes"].append("ardora-svg-light-surface")
        existing = str(node.get("width", "")).strip()
        # Preserve explicit pixel widths (e.g. small inline marks); normalize % or unset widths.
        if existing and not existing.endswith("%"):
            continue
        computed = svg_normalized_width(full_path)
        if computed:
            node["width"] = computed


def _is_pairable_figure(app, fig, docname):
    """Allow automatic side-by-side pairing only when legibility is preserved."""
    imgs = list(fig.findall(nodes.image))
    if not imgs:
        return False
    uri = imgs[0].get("uri", "")
    name = Path(uri).name.lower()
    # Never squeeze Qtenv/OSG UI captures or wide raster plots into narrow columns.
    if "qtenv" in name or not name.endswith(".svg"):
        return False
    _, full_path = app.env.relfn2path(uri, docname)
    metrics = _svg_metrics(full_path)
    if not metrics:
        return False
    vw, _, sizes, _ = metrics
    if not sizes:
        return False
    # At ~460px per column, keep median label size >= 10.5px.
    return statistics.median(sizes) * (460.0 / vw) >= 10.5


def group_adjacent_figures(app, doctree):
    """Place directly adjacent compact SVG figures into responsive side-by-side rows."""
    docname = app.env.current_document.docname
    for container in list(doctree.findall(lambda n: isinstance(n, (nodes.section, nodes.container)))):
        if "ardora-figure-row" in container.get("classes", []):
            continue
        children = list(container.children)
        i = 0
        while i < len(children):
            if isinstance(children[i], nodes.figure) and _is_pairable_figure(app, children[i], docname):
                j = i + 1
                while j < len(children) and isinstance(children[j], nodes.figure) and _is_pairable_figure(app, children[j], docname):
                    j += 1
                if j - i >= 2:
                    count = j - i
                    row_cls = "ardora-figure-row-3" if count >= 3 else "ardora-figure-row-2"
                    wrapper = nodes.container(classes=["ardora-figure-row", row_cls])
                    insert_at = container.index(children[i])
                    for fig in children[i:j]:
                        container.remove(fig)
                        wrapper += fig
                    container.insert(insert_at, wrapper)
                i = j
            else:
                i += 1


def add_dark_images(app, doctree):
    """Pair images that have a sibling ``*-dark.*`` capture for Furo's color schemes."""
    docname = app.env.current_document.docname
    for node in list(doctree.findall(nodes.image)):
        uri = node.get("uri", "")
        if not uri or "://" in uri or uri.startswith("data:"):
            continue
        classes = node.get("classes", [])
        if "only-light" in classes or "only-dark" in classes:
            continue
        _, full_path = app.env.relfn2path(uri, docname)
        full = Path(full_path)
        dark_full = full.with_name(f"{full.stem}-dark{full.suffix}")
        if not dark_full.is_file():
            continue
        node["classes"].append("only-light")
        dark_node = node.deepcopy()
        uri_path = Path(uri)
        dark_node["uri"] = str(uri_path.with_name(f"{uri_path.stem}-dark{uri_path.suffix}"))
        dark_node["classes"] = [c for c in dark_node["classes"] if c != "only-light"] + ["only-dark"]
        parent = node.parent
        parent.insert(parent.index(node) + 1, dark_node)


def _scope_svg_style(css_text, scope_class):
    """Prefix selectors in an inline SVG <style> block so rules cannot leak onto the host page."""
    # Strip comments before splitting on rule blocks.
    css_text = re.sub(r"/\*.*?\*/", "", css_text, flags=re.DOTALL)

    def prefix_rule(match):
        selectors, body = match.group(1), match.group(2)
        scoped = []
        for sel in selectors.split(","):
            s = sel.strip()
            if not s:
                continue
            scoped.append(f".{scope_class} {s}")
        return f"{', '.join(scoped)}{{{body}}}" if scoped else ""

    return re.sub(r"([^{}]+)\{([^{}]*)\}", prefix_rule, css_text)


def _prepare_inline_svg(svg_text, prefix, scope_class, img_attrs):
    """Return a page-safe inline <svg> with namespaced IDs, scoped styles, and preserved sizing."""
    svg = re.sub(r"^\s*<\?xml[^>]*\?>\s*", "", svg_text)
    svg = re.sub(r"^\s*<!DOCTYPE[^>]*>\s*", "", svg, flags=re.I)

    # Namespace every internal ID and reference so multiple figures never collide in the DOM.
    ids = set(re.findall(r'\bid\s*=\s*["\']([^"\']+)["\']', svg))
    if ids:
        svg = re.sub(
            r'(\bid\s*=\s*["\'])([^"\']+)(["\'])',
            lambda m: f"{m.group(1)}{prefix}{m.group(2)}{m.group(3)}",
            svg,
        )
        svg = re.sub(
            r'(url\(\s*["\']?#)([^"\'\)\s]+)(["\']?\s*\))',
            lambda m: f"{m.group(1)}{prefix}{m.group(2)}{m.group(3)}" if m.group(2) in ids else m.group(0),
            svg,
        )
        svg = re.sub(
            r'(\b(?:xlink:)?href\s*=\s*["\']#)([^"\']+)(["\'])',
            lambda m: f"{m.group(1)}{prefix}{m.group(2)}{m.group(3)}" if m.group(2) in ids else m.group(0),
            svg,
        )

        def prefix_idlist(match):
            tokens = [f"{prefix}{t}" if t in ids else t for t in match.group(2).split()]
            return f"{match.group(1)}{' '.join(tokens)}{match.group(3)}"

        svg = re.sub(
            r'(\baria-(?:labelledby|describedby)\s*=\s*["\'])([^"\']+)(["\'])',
            prefix_idlist,
            svg,
        )

    # Scope any embedded <style> blocks to this figure's unique class.
    svg = re.sub(
        r"(<style\b[^>]*>)(.*?)(</style>)",
        lambda m: f"{m.group(1)}{_scope_svg_style(m.group(2), scope_class)}{m.group(3)}",
        svg,
        flags=re.DOTALL | re.I,
    )

    open_match = re.search(r"<svg\b[^>]*>", svg, flags=re.I)
    if not open_match:
        return None
    open_tag = open_match.group(0)

    # Merge classes from <img> and the SVG itself plus the unique style-scoping class.
    existing_cls = re.search(r'\bclass\s*=\s*["\']([^"\']*)["\']', open_tag)
    classes = ["ardora-inline-svg", scope_class]
    for token in (img_attrs.get("class", "").split() + (existing_cls.group(1).split() if existing_cls else [])):
        if token and token not in classes:
            classes.append(token)
    open_tag = re.sub(r'\s*\bclass\s*=\s*["\'][^"\']*["\']', "", open_tag)

    # Apply Sphinx's normalized width via CSS style while letting height follow viewBox.
    style_parts = []
    existing_style = re.search(r'\bstyle\s*=\s*["\']([^"\']*)["\']', open_tag)
    if existing_style and existing_style.group(1).strip():
        style_parts.append(existing_style.group(1).strip().rstrip(";"))
    if img_attrs.get("style"):
        style_parts.append(img_attrs["style"].strip().rstrip(";"))
    elif img_attrs.get("width"):
        w = img_attrs["width"].strip()
        style_parts.append(f"width: {w if not w.isdigit() else w + 'px'}")
    open_tag = re.sub(r'\s*\bstyle\s*=\s*["\'][^"\']*["\']', "", open_tag)
    open_tag = re.sub(r'\s*\b(?:width|height)\s*=\s*["\'][^"\']*["\']', "", open_tag)

    extra = [f'class="{" ".join(classes)}"']
    if style_parts:
        extra.append(f'style="{"; ".join(style_parts)};"')
    if img_attrs.get("src"):
        extra.append(f'data-src="{img_attrs["src"]}"')
    if img_attrs.get("alt"):
        alt_escaped = img_attrs["alt"].replace('"', "&quot;")
        extra.append(f'data-alt="{alt_escaped}"')
        if "aria-labelledby=" not in open_tag and "aria-label=" not in open_tag:
            extra.append(f'aria-label="{alt_escaped}"')
    if "role=" not in open_tag:
        extra.append('role="img"')

    new_open = open_tag[:-1] + " " + " ".join(extra) + ">"
    return svg[:open_match.start()] + new_open + svg[open_match.end():]


def inline_figure_svgs(app, pagename, templatename, context, doctree):
    """Inline standalone vector SVG figures in HTML so they render with the site's loaded webfonts."""
    if not app.config.ardora_inline_svg or app.builder.format != "html":
        return
    body = context.get("body")
    if not body or ".svg" not in body:
        return
    dest_to_src = {dest: Path(app.srcdir) / src for src, dest in app.builder.images.items()}
    counter = 0

    def replace_img(match):
        nonlocal counter
        tag = match.group(0)
        attrs = dict(re.findall(r'\b([\w:-]+)\s*=\s*"([^"]*)"', tag))
        src = attrs.get("src", "")
        if "_images/" not in src or not src.lower().endswith(".svg"):
            return tag
        dest_name = src.split("_images/", 1)[1]
        if dest_name.startswith("ARDORA-") or "chapter-art" in attrs.get("class", "").split():
            return tag
        svg_path = dest_to_src.get(dest_name)
        if not svg_path or not svg_path.is_file():
            return tag
        try:
            if svg_path.stat().st_size > 200_000:
                return tag
            svg_text = svg_path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            return tag
        if "<image" in svg_text or "<script" in svg_text or "viewBox=" not in svg_text:
            return tag
        counter += 1
        prefix = f"asvg-{counter}-"
        scope_class = f"ardora-svg-s{counter}"
        inlined = _prepare_inline_svg(svg_text, prefix, scope_class, attrs)
        return inlined if inlined else tag

    context["body"] = re.sub(r'<img\b[^>]*\bsrc="[^"]*_images/[^"/]+\.svg"[^>]*/?>', replace_img, body)


def setup(app):
    app.add_config_value("ardora_inline_svg", True, "html")
    app.add_role("ned", NedRole())
    app.connect("doctree-read", normalize_svg_figure_widths, priority=350)
    app.connect("doctree-read", add_dark_images, priority=400)
    app.connect("doctree-read", group_adjacent_figures, priority=450)
    app.connect("doctree-read", check_ned_roles)
    app.connect("html-page-context", inline_figure_svgs)
