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
INET_NEDDOC = "https://inet.omnetpp.org/docs/4.7/api/types"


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
        # INET 4.7's Sphinx reference uses a different filename for MSG types.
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


def build_manual(source, check=False):
    source.mkdir()
    (source / "index.rst").symlink_to(ROOT / "doc/index.rst")
    for path in ("doc/src", "doc/project", "tutorials", "showcases", "images"):
        target = source / path
        target.parent.mkdir(exist_ok=True)
        target.symlink_to(ROOT / path)

    # Reuse the tested installation steps and the compatibility matrix.
    readme = (ROOT / "README.md").read_text()
    install = readme[readme.index("## Build and run on Linux"):readme.index("### Reproduce the three replays")]
    (source / "install.md").write_text(install.replace("## ", "# ", 1).replace("### ", "## "))
    compatibility = (ROOT / "COMPATIBILITY.md").read_text()
    compatibility = compatibility.replace("README.md#build-and-run-on-linux", "install.md")
    compatibility = compatibility.replace('href="README.md"', 'href="index.html"')
    compatibility = compatibility.replace('src="images/maritime/svg/', 'src="_static/')
    # Keep GitHub-facing links usable in the checkout and resolve local NED
    # pages when building the standalone manual.
    compatibility = re.sub(r"\[(\w+)\]\(https://mgonzalezlopezudc\.github\.io/ardora/ned/ardora\.[\w.]+\.\1\.html\)",
                           r"{ned}`\1`", compatibility)
    (source / "COMPATIBILITY.md").write_text(compatibility)
    builder = "dummy" if check else "html"
    output = source.parent / "check" if check else OUT
    subprocess.run(["sphinx-build", "-W", "-q", "-b", builder, "-c", "doc",
                    "-d", source.parent / "doctrees", source, output], check=True)


if __name__ == "__main__":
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
