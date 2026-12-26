"""Check project documentation and the standalone NED package boundary."""
from functools import cache
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit

from markdown_it import MarkdownIt


ROOT = Path(__file__).resolve().parents[3]
MARKDOWN = MarkdownIt().enable("table")


@cache
def parse(path):
    tokens = MARKDOWN.parse(path.read_text(encoding="utf-8"))
    anchors = set()
    links = []
    for index, token in enumerate(tokens):
        if token.type != "inline":
            continue
        if index and tokens[index - 1].type == "heading_open":
            title = "".join(child.content for child in token.children)
            base = re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-")
            anchor = base
            suffix = 0
            while anchor in anchors:
                suffix += 1
                anchor = f"{base}-{suffix}"
            anchors.add(anchor)
        for child in token.children:
            if child.type in ("link_open", "image"):
                attribute = "href" if child.type == "link_open" else "src"
                links.append((token.map[0] + 1, child.attrGet(attribute)))
    return anchors, links


def problems(root):
    parse.cache_clear()
    for path in sorted((root / "doc/project").rglob("*.md")):
        # Historical evidence may describe files from another revision.
        if path.parent.name in {"guide", "design", "domain", "rule", "requirement"}:
            for number, line in enumerate(path.read_text().splitlines(), 1):
                for name in re.findall(r"(?<![\w./-])(?:tests|showcases|tutorials|examples)/[\w./-]+\.(?:test|ini)\b", line):
                    if not (root / name).is_file():
                        yield f"{path.relative_to(root)}:{number}: missing example {name}"
        for line, url in parse(path)[1]:
            link = urlsplit(url)
            if link.scheme or link.netloc:
                continue
            target = (path.parent / unquote(link.path)).resolve() if link.path else path
            if not target.is_relative_to(root) or not target.exists():
                yield f"{path.relative_to(root)}:{line}: missing local target {url}"
            elif (link.fragment and target.suffix == ".md"
                  and unquote(link.fragment) not in parse(target)[0]):
                yield f"{path.relative_to(root)}:{line}: missing heading {url}"

    source = root / "src"
    for folder in (source / "ardora", root / "tests"):
        for path in sorted(folder.rglob("*")):
            # The native runner creates and removes generated probes while
            # this scan may be reading the original fixtures alongside them.
            if folder == root / "tests" and any(part.startswith(".ardora-test.") for part in path.relative_to(folder).parts[:-1]):
                continue
            if path.suffix not in (".cc", ".h", ".test") or path.stem.endswith("_m") or "vendor" in path.parts:
                continue
            for name in re.findall(r'^\s*#\s*include\s*[<"]inet/([^>"]+)[>"]', path.read_text(), re.M):
                if (source / "ardora" / name).is_file():
                    yield f"{path.relative_to(root)}: check inet/{name} against ardora/{name}"
    for path in sorted((source / "ardora").rglob("*.ned")):
        expected = ".".join(path.parent.relative_to(source).parts)
        text = path.read_text(encoding="utf-8")
        package = re.search(r"^\s*package\s+([\w.]+)\s*;", text, re.M)
        if not package or package[1] != expected:
            yield f"{path.relative_to(root)}: expected package {expected}"
        # Detect explicit imports left behind by the extraction from INET.
        for name in re.findall(r"^\s*import\s+inet\.([\w.]+)\s*;", text, re.M):
            local = source / "ardora" / (name.replace(".", "/") + ".ned")
            if local.is_file():
                yield f"{path.relative_to(root)}: check inet.{name} against ardora.{name}"


if __name__ == "__main__":
    errors = list(problems(ROOT))
    if errors:
        raise SystemExit("\n".join(errors))
    print("Project Markdown links and ARDORA NED packages passed.")
