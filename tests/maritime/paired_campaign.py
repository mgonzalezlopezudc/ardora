"""Fixed-design experiments with one independently restartable block per seed."""

import hashlib
import json
import math
import os
from pathlib import Path
import platform
import random
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def _encode(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()


def _digest(value):
    return hashlib.sha256(_encode(value)).hexdigest()


def uniform(seed, *keys):
    """One draw per exogenous opportunity, unaffected by policy execution order."""
    data = hashlib.blake2b(_encode([seed, *keys]), digest_size=8).digest()
    return (int.from_bytes(data, "big") >> 11) / 2**53


def paired_interval(differences):
    """Pointwise percentile interval, resampling whole paired deployments."""
    values = tuple(differences)
    n = len(values)
    if n < 2 or not all(math.isfinite(x) for x in values):
        raise ValueError("need at least two finite deployment differences")
    rng = random.Random(20261229)
    means = sorted(sum(rng.choices(values, k=n)) / n for _ in range(2000))
    return dict(n=n, mean=statistics.fmean(values), lower=means[49], upper=means[1950])


def _sources(paths):
    result = {}
    for path in [Path(__file__), *paths]:
        path = Path(path).resolve()
        name = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
        with path.open('rb') as stream:
            result[str(name)] = hashlib.file_digest(stream, "sha256").hexdigest()
    return result


def _identity(paths):
    # A model edited and restored inside a run has the same digest but a
    # different change time. Check this too before committing a seed.
    return [(s.st_dev, s.st_ino, s.st_ctime_ns, s.st_size)
            for s in (Path(p).stat() for p in [__file__, *paths])]


def _write(path, value):
    data = _encode(value) + b"\n"
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        f.write(data)
    os.replace(f.name, path)


def campaign(out, design, sources, seeds, run):
    """Evaluate run(seed) for all arms together and return JSON records in design order.

    The caller lists all dependencies (including native libraries for native runs)
    and verifies arm membership and event accounting before returning each block.
    Keep one writer per output directory. A failed block leaves no completion mark.
    """
    out = Path(out)
    seeds, sources = list(seeds), list(sources)
    if not design or not sources or not seeds or not all(type(s) is int for s in seeds) or len(set(seeds)) != len(seeds):
        raise ValueError("expected design, sources and distinct integer seeds")
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    identity = _identity(sources)
    manifest = dict(schema=1, revision=revision, python=platform.python_version(), design=design,
                    sources=_sources(sources), seeds=seeds)
    key = _digest(manifest)

    def unchanged():
        if _identity(sources) != identity or _digest(manifest) != key:
            raise ValueError("inputs changed during campaign")

    out.mkdir(parents=True, exist_ok=True)
    spec = out / "manifest.json"
    if spec.exists():
        if _digest(json.loads(spec.read_bytes())) != key:
            raise ValueError("campaign inputs changed, use a fresh output directory")
    elif any(out.iterdir()):
        raise ValueError("nonempty directory without a campaign manifest")
    else:
        _write(spec, manifest)
    complete = out / "complete.json"
    expected = json.loads(complete.read_bytes()) if complete.exists() else None
    rows = []
    hashes = {}
    for seed in seeds:
        path = out / f"seed-{seed}.json"
        if path.exists():
            block = json.loads(path.read_bytes())
        else:
            if complete.exists():
                raise ValueError(f"missing completed block {seed}")
            unchanged()
            row = run(seed)
            unchanged()
            body = dict(campaign=key, seed=seed, result=row)
            block = dict(body=body, sha256=_digest(body))
            if not isinstance(row, dict) or not row:
                raise ValueError(f"empty block {seed}")
            _write(path, block)
            block = json.loads(path.read_bytes())
        body = block["body"]
        if (body["campaign"] != key or body["seed"] != seed or _digest(body) != block["sha256"]
                or not isinstance(body["result"], dict) or not body["result"]):
            raise ValueError(f"invalid block {seed}")
        rows.append(body["result"])
        hashes[str(seed)] = block["sha256"]
    unchanged()
    if _sources(sources) != manifest["sources"]:
        raise ValueError("inputs changed during campaign")
    summary = dict(campaign=key, blocks=hashes)
    if complete.exists():
        if expected != summary:
            raise ValueError("invalid completion record")
    else:
        _write(complete, summary)
    return rows
