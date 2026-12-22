"""Sphinx configuration for ARDORA."""
from pathlib import Path
from functools import cache
import re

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
    app.connect("doctree-read", add_dark_images, priority=400)
    app.connect("doctree-read", check_ned_roles)
