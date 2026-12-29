"""Build the standalone site from the ARDORA root."""
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out/docs"
INET = Path(os.environ.get("INET_ROOT", ROOT.parent / "inet")).resolve()
INET_NEDDOC = "https://inet.omnetpp.org/docs/4.8/api/types"


def build_ned(work):
    # INET's .nedexclusions describes one simulation build. Include optional
    # types such as OSG visualizers without changing the user's project.
    inet = work / "inet"
    inet.mkdir()
    shutil.copy(INET / ".project", inet)
    (inet / ".nedfolders").write_text("src\n")
    (inet / "src").symlink_to(INET / "src", target_is_directory=True)
    (inet / "images").symlink_to(INET / "images", target_is_directory=True)
    subprocess.run([
        os.environ.get("OPP_NEDDOC", "opp_neddoc"), "--verbose",
        "-r", inet, "-l", f"inet={INET_NEDDOC}",
        # OMNeT++ 6.5's SVG exporter cannot draw dashed canvas figures.
        "--network-diagrams", "--usage-diagrams", "--inheritance-diagrams", "--raster-images",
        "-o", work, ROOT,
    ], check=True)
    # The IDE launcher can return success even when Eclipse fails to start.
    generated = work / "ardora/doc/neddoc"
    if not (generated / "index.html").is_file():
        raise SystemExit("opp_neddoc produced no index. Check the OMNeT++ IDE and display.")
    style_ned(generated)
    if OUT.exists():
        shutil.rmtree(OUT)
    shutil.copytree(generated, OUT / "ned")


def style_ned(generated):
    head = """<link rel="icon" href="../_static/ARDORA-emblem.svg">
<link rel="stylesheet" href="../_static/ardora.css">
"""
    home = """<a class="ardora-home" href="../index.html">
      <img src="../_static/ARDORA-wordmark-bioluminescence.svg" alt="ARDORA documentation">
    </a>
    """
    # OMNeT++ 6.5 nests the header inside main. Material Design Lite expects
    # a direct child for fixed headers and otherwise fails to initialize.
    for page in generated.glob("*.html"):
        html = page.read_text()
        if '<main class="mdl-layout__content">\n    <header' in html:
            html = html.replace(" mdl-layout--fixed-header", "")
        html = html.replace("</head>", head + "</head>", 1)
        html = html.replace('<nav id="side-nav"', home + '<nav id="side-nav"', 1)
        # INET's Sphinx reference uses a different filename for MSG types.
        html = re.sub(rf'{re.escape(INET_NEDDOC)}/(inet-[\w-]+)\.html',
                      lambda match: f"{INET_NEDDOC}/msg-{match[1].replace('-', '--')}.html", html)
        # Usage maps link inner types to nonexistent pages. Their definitions
        # are in the enclosing network's source listing (e.g. channel Wire).
        for name in re.findall(rf'href="{re.escape(page.stem)}\.(\w+)\.html"', html):
            target = f"{page.stem}.{name}.html"
            if not (generated / target).exists():
                html = html.replace(f'href="{target}"', 'href="#source"')
                html = html.replace('<pre class="src">', '<pre class="src" id="source">', 1)
        page.write_text(html)


def link_to(path, target):
    # A moved worktree must not keep reading sources from its previous path.
    if path.is_symlink() and path.readlink() != target:
        path.unlink()
    if not path.is_symlink():
        path.symlink_to(target, target_is_directory=target.is_dir())


def write_if_changed(path, text):
    # Sphinx uses modification times to decide which sources to read again.
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def build_manual(source, check=False, output=OUT):
    source.mkdir(exist_ok=True)
    link_to(source / "index.rst", ROOT / "doc/index.rst")
    for path in ("doc/src", "doc/project", "tutorials", "showcases", "images"):
        target = source / path
        target.parent.mkdir(exist_ok=True)
        link_to(target, ROOT / path)

    # Reuse the tested installation steps and the compatibility matrix.
    readme = (ROOT / "README.md").read_text()
    install = readme[readme.index("## Build and run on Linux"):readme.index("### Reproduce the three replays")]
    write_if_changed(source / "install.md", install.replace("## ", "# ", 1).replace("### ", "## "))
    compatibility = (ROOT / "COMPATIBILITY.md").read_text()
    compatibility = compatibility.replace("README.md#build-and-run-on-linux", "install.md")
    compatibility = compatibility.replace('href="README.md"', 'href="index.html"')
    compatibility = compatibility.replace('src="images/brand/', 'src="_static/')
    # Keep GitHub-facing links usable in the checkout and resolve local NED
    # pages when building the standalone manual.
    compatibility = re.sub(r"\[(\w+)\]\(https://mgonzalezlopezudc\.github\.io/ardora/ned/ardora\.[\w.]+\.\1\.html\)",
                           r"{ned}`\1`", compatibility)
    write_if_changed(source / "COMPATIBILITY.md", compatibility)
    builder = "dummy" if check else "html"
    if check:
        output = source.parent / "check"
    subprocess.run(["sphinx-build", "-W", "-q", "-b", builder, "-c", "doc",
                    "-d", source.parent / "doctrees", source, output], check=True)


def preview_theme():
    """Refresh only the manual assets already referenced by preview pages."""
    from jinja2 import StrictUndefined
    from jinja2.sandbox import SandboxedEnvironment

    html = ROOT / "out/preview/html"
    if not (html / "index.html").is_file():
        raise SystemExit("Run make preview-manual first.")
    source = ROOT / "doc/_static"
    target = html / "_static"
    # This template uses only local variables. Fail if it starts relying on
    # Sphinx context instead of silently substituting empty strings.
    template = (source / "ardora-book.css.jinja").read_text()
    css = SandboxedEnvironment(undefined=StrictUndefined).from_string(template).render()
    write_if_changed(target / "ardora-book.css", css)
    for name in ("ardora.css", "instruments.css", "ardora-ui.js", "instruments.js"):
        shutil.copyfile(source / name, target / name)


def preview_manual():
    work = ROOT / "out/preview"
    html = work / "html"
    html.mkdir(parents=True, exist_ok=True)
    for folder, page in (("ned", "index.html"), ("cpp", "annotated.html")):
        if not (OUT / folder / page).is_file():
            raise SystemExit("Run make docs first to generate the NED and C++ references.")
        link_to(html / folder, OUT / folder)

    # NED roles resolve against generated filenames at read time. Read them
    # again after regenerating the reference or changing our Sphinx hooks.
    cache = work / "doctrees/environment.pickle"
    inputs = (OUT / "ned/index.html", ROOT / "doc/conf.py", Path(__file__))
    if cache.exists() and any(path.stat().st_mtime_ns > cache.stat().st_mtime_ns for path in inputs):
        cache.unlink()
    try:
        build_manual(work / "manual", output=html)
    except subprocess.CalledProcessError:
        # A failed read can leave a cached page whose warning would disappear.
        cache.unlink(missing_ok=True)
        raise
    print(f"Open {html / 'index.html'}")


if __name__ == "__main__":
    if sys.argv[1:] == ["--theme"]:
        preview_theme()
        sys.exit(0)
    if sys.argv[1:] == ["--preview"]:
        preview_manual()
        sys.exit(0)
    if sys.argv[1:] == ["--check"]:
        with TemporaryDirectory() as directory:
            build_manual(Path(directory) / "manual", check=True)
        sys.exit(0)
    if not (INET / "src/inet").is_dir():
        raise SystemExit("Set INET_ROOT to an INET checkout")
    for command in (os.environ.get("OPP_NEDDOC", "opp_neddoc"), "doxygen", "dot"):
        if not shutil.which(command):
            raise SystemExit(f"Missing documentation tool: {command}")
    with TemporaryDirectory() as directory:
        work = Path(directory)
        build_ned(work)
        subprocess.run(["doxygen", "doc/Doxyfile"], check=True)
        build_manual(work / "manual")
    print(f"Open {OUT / 'index.html'}")
