"""Sphinx configuration for ARDORA."""
from pathlib import Path

from docutils import nodes
from sphinx.util.docutils import SphinxRole
from sphinx.util.osutil import relative_uri

project = "ARDORA"
extensions = ["myst_parser", "sphinx.ext.graphviz", "sphinxcontrib.video"]
include_patterns = ["index.rst", "install.md", "COMPATIBILITY.md", "doc/src/api.rst", "doc/src/**/*.rst",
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


class NedRole(SphinxRole):
    def run(self):
        matches = list((Path(self.env.app.outdir) / "ned").glob(f"ardora.*.{self.text}.html"))
        if len(matches) != 1:
            return [], [self.inliner.reporter.error(f"Cannot resolve NED type {self.text}", line=self.lineno)]
        uri = relative_uri(self.env.docname + ".html", "ned/" + matches[0].name)
        return [nodes.reference(self.rawtext, self.text, refuri=uri)], []


def setup(app):
    app.add_role("ned", NedRole())
