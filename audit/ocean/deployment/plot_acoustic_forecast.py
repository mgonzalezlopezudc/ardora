# SPDX-License-Identifier: LGPL-3.0-or-later
"""Draw conditional link memory and score changes from the recorded results."""

import argparse
import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, PercentFormatter, ScalarFormatter


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    results = json.loads(args.results.read_text())
    palette = {"navy": "#182d3b", "blue": "#2e6c9e", "rust": "#b44d26", "teal": "#117d73", "gray": "#737f88"}
    plt.rcParams.update({"font.size": 11, "text.color": palette["navy"], "axes.labelcolor": palette["navy"],
                         "xtick.color": palette["navy"], "ytick.color": palette["navy"], "axes.edgecolor": "#cbd7dc"})
    fig, axes = plt.subplots(2, 2, figsize=(10.5, 6.7), sharex=True, sharey="col", layout="constrained")
    fig.suptitle("Recent flags add the most information at short ages", fontsize=18, fontweight="bold")
    axes[0, 0].set_title("Correlation between past and future flags", loc="left", fontweight="bold")
    axes[0, 1].set_title("Gain from adding state to a link forecast", loc="left", fontweight="bold")
    for (left, right), site in zip(axes, ("werbellin", "sesimbra")):
        periods = results["campaigns"][site]
        age = sorted(map(int, periods))
        rows = [periods[str(seconds)] for seconds in age]
        matched = [results["same_target_sensitivity"][site][str(seconds)] for seconds in age]
        for ax in (left, right):
            ax.set_xscale("log")
            ax.xaxis.set_major_locator(FixedLocator(age))
            ax.xaxis.set_major_formatter(ScalarFormatter())
            ax.tick_params(which="minor", bottom=False, left=False)
            ax.spines[["right", "top"]].set_visible(False)
            ax.grid(axis="y", color="#e0e8ec", linewidth=0.8)
            ax.axvline(results["primary_lag_s"], color="#e4edf1", linewidth=8, zorder=0)
            ax.axhline(0, color="#a2b3bb", linewidth=0.85)
        left.set_ylabel(site.title(), labelpad=12, fontweight="bold")
        left.set_ylim(-0.15, 0.94)
        left.set_yticks([0, 0.25, 0.5, 0.75])
        for label, key, style, color in (("Pooled", "pooled_correlation", "^-", "gray"),
                                         ("Within link", "within_link_correlation", "o-", "blue"),
                                         ("Within link and block", "within_link_block_correlation", "s-", "teal")):
            left.plot(age, [row[key] for row in rows], style, lw=2, ms=5, color=palette[color], label=label)
        right.set_ylim(-0.13, 0.59)
        right.set_yticks([0, 0.2, 0.4])
        right.yaxis.set_major_formatter(PercentFormatter(1))
        for data, style, color, label in ((rows, "s-", "rust", "All valid targets at each age"),
                                          (matched, "o--", "blue", "Identical targets at every age")):
            gain = [1 - row["brier"]["link_state"] / row["brier"]["link_constant"] for row in data]
            right.plot(age, gain, style, lw=2, ms=5, color=palette[color], label=label)
    axes[1, 0].legend(loc="upper right", frameon=False, labelspacing=0.25)
    axes[1, 1].legend(loc="upper right", frameon=False, labelspacing=0.25)
    for ax in axes[1]:
        ax.set_xlabel("Age of previous observation (s)")
    fig.savefig(args.output, dpi=150, facecolor="white")


if __name__ == "__main__":
    main()
