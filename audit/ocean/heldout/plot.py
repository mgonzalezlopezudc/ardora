#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot the age sensitivity of the held-out ASUNA probabilities and scores."""

import argparse
import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import PercentFormatter, ScalarFormatter


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = json.loads(args.results.read_text())
    adjacent = result["results"]["adjacent"]
    ages = sorted(map(int, adjacent))
    rows = [adjacent[str(age)] for age in ages]
    navy, blue, rust, teal, gray = "#172b39", "#376c9c", "#b44d26", "#157569", "#636f77"
    plt.rcParams.update({"font.size": 10.5, "text.color": navy, "axes.labelcolor": navy,
                         "xtick.color": navy, "ytick.color": navy, "axes.edgecolor": "#ccd7dc"})
    fig, (observed, error) = plt.subplots(1, 2, figsize=(10.5, 4.65), layout="constrained")
    fig.suptitle("A lake-trained predictor overestimates sea-link availability", fontweight="bold", fontsize=16)
    for ax in (observed, error):
        ax.spines[["right", "top"]].set_visible(False)
        ax.set_xscale("log")
        ax.set_xticks(ages)
        ax.xaxis.set_major_formatter(ScalarFormatter())
        ax.set_xlabel("Age of previous observation (s)")
        ax.grid(axis="y", color="#dbe4e8", linewidth=0.8)
        ax.axvline(result["primary_lag_s"], color="#e0e9ee", linewidth=8, zorder=0)
        ax.tick_params(which="minor", bottom=False, left=False)
    observed.set_title("Availability after an up flag", loc="left", fontweight="bold")
    observed.plot(ages, [row["werbellin_fit"]["after_up"] for row in rows], "o-", color=blue,
                  lw=2, label="Werbellin fit")
    observed.plot(ages, [row["sesimbra"]["availability_after_up"] for row in rows], "s-", color=rust,
                  lw=2, label="Sesimbra holdout")
    observed.set_ylim(0, 1)
    observed.yaxis.set_major_formatter(PercentFormatter(1))
    observed.legend(loc="center right", frameon=False)
    error.set_title("Forecast error at Sesimbra", loc="left", fontweight="bold")
    error.set_ylabel("Brier score (log scale)")
    error.set_yscale("log")
    for key, label, style, color in (("constant", "Lake constant", "^-", gray),
                                    ("conditioned", "Lake fit by past state", "o-", blue),
                                    ("repeat_last", "Repeat last flag", "s-", rust),
                                    ("always_down", "Always down", "D--", teal)):
        error.plot(ages, [row["sesimbra"]["brier_" + key] for row in rows], style, color=color,
                   lw=2, ms=5, label=label)
    error.set_yticks([0.003, 0.01, 0.03, 0.1, 0.3], ["0.003", "0.01", "0.03", "0.1", "0.3"])
    error.legend(loc="center right", frameon=True, facecolor="white", edgecolor="none", framealpha=0.95)
    fig.savefig(args.output, dpi=150, facecolor="white")


if __name__ == "__main__":
    main()
