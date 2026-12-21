"""Build the standalone site from the ARDORA root."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out/docs"
INET = Path(os.environ["INET_ROOT"]).resolve()


def build_ned(work):
    # INET's .nedexclusions describes one simulation build. Include optional
    # types such as OSG visualizers without changing the user's project.
    inet = work / "inet"
    inet.mkdir()
    shutil.copy(INET / ".project", inet)
    (inet / ".nedfolders").write_text("src\n")
    (inet / "src").symlink_to(INET / "src", target_is_directory=True)
    subprocess.run([
        os.environ.get("OPP_NEDDOC", "opp_neddoc"), "--verbose",
        "-r", inet, "-l", "inet=https://inet.omnetpp.org/docs/neddoc",
        "--no-network-diagrams", "--no-usage-diagrams", "--no-inheritance-diagrams",
        "-o", work, ROOT,
    ], check=True)
    # The IDE launcher can return success even when Eclipse fails to start.
    generated = work / "ardora/doc/neddoc"
    if not (generated / "index.html").is_file():
        raise SystemExit("opp_neddoc produced no index. Check the OMNeT++ IDE and display.")
    # OMNeT++ 6.5 nests the header inside main. Material Design Lite expects
    # a direct child for fixed headers and otherwise fails to initialize.
    for page in generated.glob("*.html"):
        html = page.read_text()
        if '<main class="mdl-layout__content">\n    <header' in html:
            page.write_text(html.replace(" mdl-layout--fixed-header", ""))
    if OUT.exists():
        shutil.rmtree(OUT)
    shutil.copytree(generated, OUT / "ned")


def build_manual(source):
    source.mkdir()
    (source / "index.rst").symlink_to(ROOT / "doc/index.rst")
    for path in ("doc/src", "tutorials", "showcases", "images"):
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
    (source / "COMPATIBILITY.md").write_text(compatibility)
    subprocess.run(["sphinx-build", "-W", "-q", "-b", "html", "-c", "doc",
                    "-d", source.parent / "doctrees", source, OUT], check=True)


if __name__ == "__main__":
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
