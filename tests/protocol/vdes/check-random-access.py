#!/usr/bin/env python3
"""Check RF allocations across the fixed, independently seeded trials."""

import re
import sys
from collections import Counter
from pathlib import Path


def main():
    profile, path = sys.argv[1:]
    profiles = {
        # Pearson chi-square upper 0.1% points for 4 and 36 degrees of
        # freedom. All expected bin counts are at least five.
        "terrestrial": (r"Ordinary terrestrial lane (\d+)", range(1, 6), 150, 18.467),
        "satellite": (r"Ordinary satellite RAC index (\d+)", range(37), 259, 67.985),
    }
    pattern, choices, trials, cutoff = profiles[profile]
    observations = Counter(map(int, re.findall(pattern, Path(path).read_text())))
    if sum(observations.values()) != trials or observations.keys() - set(choices):
        raise SystemExit(f"Expected {trials} legal {profile} observations, got {dict(observations)}")
    expected = trials / len(choices)
    statistic = sum((observations[choice] - expected) ** 2 / expected for choice in choices)
    counts = [observations[choice] for choice in choices]
    print(f"{profile} RF counts: {counts}, chi-square {statistic:.3f}, limit {cutoff:.3f}")
    if statistic > cutoff:
        raise SystemExit(f"{profile} access choices exceed the preset imbalance limit")


if __name__ == "__main__":
    main()
