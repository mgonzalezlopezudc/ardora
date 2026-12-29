# SPDX-License-Identifier: LGPL-3.0-or-later
"""Show how cross-campaign forecast errors depend on target availability."""

import argparse
import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

MODELS = (("pooled", "Pooled or unseen link"), ("separation", "Separation group"),
          ("previous_state", "Previous state"), ("separation_and_state", "Separation and state"),
          ("repeat_last", "Repeat last flag"), ("always_down", "Always down"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    results = json.loads(args.results.read_text())
    navy, blue, rust = "#172b39", "#376c9c", "#b44d26"
    plt.rcParams.update({"font.size": 11, "text.color": navy, "axes.labelcolor": navy,
                         "xtick.color": navy, "ytick.color": navy, "axes.edgecolor": "#ccd7dc"})
    fig, axes = plt.subplots(1, 2, sharey=True, figsize=(10.5, 4.65), layout="constrained")
    lag = results["primary_lag_s"]
    fig.suptitle(f"Transfer error with a {lag}-second-old observation", fontsize=18, fontweight="bold")
    models, labels = zip(*MODELS)
    positions = range(len(models))
    for ax, campaign, direction in zip(axes, ("sesimbra", "werbellin"), ("Werbellin → Sesimbra", "Sesimbra → Werbellin")):
        holdout = results["folds"][f"campaign/{campaign}"]["ages"][str(lag)]["holdout"]
        all_values = [holdout["brier"][model] for model in models]
        available_values = [holdout["available_brier"][model] for model in models]
        ax.set_title(f"{direction}\n{holdout['available_targets']:,} available of {holdout['pairs']:,} targets",
                     loc="left", fontsize=12, linespacing=1.5)
        ax.hlines(positions, all_values, available_values, color="#c4d2d9", lw=1.5)
        ax.scatter(all_values, positions, color=blue, s=48, zorder=2, label="All targets")
        ax.scatter(available_values, positions, color=rust, s=45, marker="D", zorder=2, label="Available targets only")
        ax.set_xlim(-0.02, 1.04)
        ax.set_xticks([0, 0.25, 0.5, 0.75, 1])
        ax.set_yticks(positions, labels)
        ax.set_xlabel("Brier score (lower is better)")
        ax.spines[["right", "top", "left"]].set_visible(False)
        ax.tick_params(axis="y", length=0)
        ax.grid(axis="x", color="#e0e8ec", linewidth=0.8)
    axes[0].invert_yaxis()
    handles, labels = axes[-1].get_legend_handles_labels()
    fig.legend(handles, labels, loc="outside lower center", ncols=2, frameon=False)
    fig.savefig(args.output, dpi=150, facecolor="white")


if __name__ == "__main__":
    main()
