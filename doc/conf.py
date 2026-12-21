"""Sphinx configuration for ARDORA."""
from pathlib import Path
from functools import cache
import re

from docutils import nodes
from sphinx.util.docutils import SphinxRole
from sphinx.util.osutil import relative_uri

project = "ARDORA"
extensions = ["myst_parser", "sphinx.ext.graphviz", "sphinxcontrib.video"]
include_patterns = ["index.rst", "install.md", "COMPATIBILITY.md", "doc/src/api.rst", "doc/src/**/*.rst",
                    "doc/project/guide/*.md", "doc/project/rule/*.md", "doc/project/design/*.md",
                    "doc/project/domain/*.md", "doc/project/requirement/*.md",
                    "showcases/**/*.rst", "tutorials/**/*.rst"]
html_theme = "furo"
html_static_path = ["_static"]
html_css_files = ["ardora.css"]
html_title = "ARDORA documentation"
html_logo = "../images/maritime/svg/ARDORA-wordmark-bioluminescence.svg"
html_favicon = "../images/maritime/svg/ARDORA-emblem.svg"
html_theme_options = {
    "sidebar_hide_name": True,
    "light_css_variables": {"color-brand-primary": "#005c88", "color-brand-content": "#006a85"},
    "dark_css_variables": {"color-brand-primary": "#52dbef", "color-brand-content": "#74dfee"},
}
graphviz_output_format = "svg"


@cache
def ned_names():
    # Headless checks have no generated API pages. One file can declare several types.
    declarations = re.compile(r"^\s*(?:simple|module|network|channel|moduleinterface|channelinterface)\s+(\w+)", re.M)
    return [name for path in (Path(__file__).resolve().parents[1] / "src/ardora").rglob("*.ned")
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


def setup(app):
    app.add_role("ned", NedRole())
