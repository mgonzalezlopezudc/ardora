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
include_patterns = ["index.rst", "install.md", "COMPATIBILITY.md", "doc/src/api.rst", "doc/src/**/*.rst",
                    "doc/project/guide/*.md", "doc/project/rule/*.md", "doc/project/design/*.md",
                    "doc/project/domain/*.md", "doc/project/requirement/*.md",
                    "showcases/**/*.rst", "tutorials/**/*.rst"]
html_theme = "furo"
templates_path = ["_templates"]
html_static_path = ["_static"]
html_css_files = ["ardora.css", "ardora-book.css"]
html_js_files = ["ardora-ui.js"]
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
def svg_normalized_width(svg_path):
    """Compute a display width (px) so SVG labels render consistently near 13.5px."""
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
    sizes = [float(x) for x in re.findall(r'font-size\s*[:=]\s*["\']?\s*([\d.]+)', text)]
    if not sizes:
        # Path-outlined SVGs (no <text> font-size): keep near native width, capped.
        return f"{round(min(max(vw, 520), 820))}px"
    median_fs = statistics.median(sizes)
    if median_fs <= 0:
        return None
    raw_width = vw * (13.5 / median_fs)
    ntext = text.count("<text")
    if vh > vw * 1.15:
        max_width = 620
    elif ntext < 12:
        max_width = 760
    else:
        max_width = 940
    return f"{round(max(480, min(max_width, raw_width)))}px"


@cache
def svg_needs_light_surface(svg_path):
    """Return True if an SVG has a transparent canvas with dark text (needs light backing in Dark Mode)."""
    try:
        text = Path(svg_path).read_text(errors="ignore")
    except OSError:
        return False
    # A light panel inside a reusable icon only covers part of that icon.
    # Ignore symbol artwork when checking the canvas and its labels.
    text = re.sub(r"<symbol\b[^>]*>.*?</symbol>", "", text, flags=re.DOTALL)
    has_bg = bool(
        re.search(r'<rect[^>]*width=["\'](?:100%|[\d.]+)["\'][^>]*fill=["\'](?:#[fFeEdD]|url\(#mm-canvas|white)', text)
        or re.search(r'<rect[^>]*fill=["\'](?:#[fFeEdD]|url\(#mm-canvas|white)["\'][^>]*width=["\'](?:100%|[\d.]+)', text)
    )
    has_dark_text = bool(
        re.search(r'fill[:=]\s*["\']?\s*(?:#103550|#12334c|#0d2538|#000|#111|#222|#333|#48657a)', text, re.I)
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
    try:
        text = Path(full_path).read_text(errors="ignore")
    except OSError:
        return False
    vb = re.search(r'<svg[^>]*\bviewBox=["\']\s*[\d.-]+\s+[\d.-]+\s+([\d.]+)\s+([\d.]+)', text)
    if not vb:
        return False
    vw = float(vb.group(1))
    sizes = [float(x) for x in re.findall(r'font-size\s*[:=]\s*["\']?\s*([\d.]+)', text)]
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


def setup(app):
    app.add_role("ned", NedRole())
    app.connect("doctree-read", normalize_svg_figure_widths, priority=350)
    app.connect("doctree-read", add_dark_images, priority=400)
    app.connect("doctree-read", group_adjacent_figures, priority=450)
    app.connect("doctree-read", check_ned_roles)
