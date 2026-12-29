# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare the warning witnesses in two restored-coast runs (run 0, seed 0)."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D


NAVY = "#182d3b"
WAIT = "#a3b4be"
PATHS = {"ter": ("#2e6c9e", "o", "Terrestrial"), "sat": ("#b44d26", "s", "Satellite"),
         "dtn": ("#117d73", "D", "Collection vessel")}


def read(folder, table):
    with (folder / f"{table}.csv").open() as stream:
        return list(csv.DictReader(stream))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    packets = read(args.folder, "packets")
    summary = {r["case"]: r for r in read(args.folder, "summary")}
    plt.rcParams.update({"font.size": 11, "text.color": NAVY, "axes.labelcolor": NAVY,
                         "xtick.color": NAVY, "ytick.color": NAVY, "axes.edgecolor": "#cbd7dc"})
    fig, axes = plt.subplots(1, 2, figsize=(11.6, 5.3))
    fig.subplots_adjust(left=.077, right=.985, bottom=.22, top=.69, wspace=.23)
    fig.suptitle("Six deliveries, two different warning times", y=.98, fontsize=18, fontweight="bold")
    handles = [Line2D([], [], lw=3, color=WAIT, label="Sample to handoff")]
    for color, marker, label in PATHS.values():
        handles.append(Line2D([], [], lw=2, marker=marker, color=color, label=label))
    handles.append(Line2D([], [], color=NAVY, ls="--", label="Warning"))
    fig.legend(handles=handles, loc="upper center", bbox_to_anchor=(.5, .91), ncol=5, frameon=False,
               columnspacing=1.5)
    for ax, (case, title) in zip(axes, (("CoastRestoreAlone", "A   Wait for the coast"),
                                         ("CoastRestore", "B   Use available paths"))):
        rows = [r for r in packets if r["case"] == case]
        if [(r["source"], r["scan"]) for r in rows] != [(i, s) for s in "01" for i in ("42", "43", "44")]:
            raise ValueError(f"{case}: missing or unordered reports")
        warning = float(summary[case]["warning_delay_s"])
        ax.set_title(title, fontsize=13, loc="left", fontweight="bold", pad=15)
        ax.set_title(f"{warning:.2f} s", fontsize=13, loc="right", fontweight="bold", pad=15)
        ax.set_xlim(-.7, 40.7)
        ax.set_ylim(-.6, 6.7)
        ax.set_xticks(range(0, 41, 5))
        ys = (6, 5, 4, 2, 1, 0)
        ax.set_yticks(ys, [r["source"] for r in rows])
        ax.tick_params(length=0, pad=6)
        ax.spines[["right", "top", "left"]].set_visible(False)
        ax.axvspan(0, 11, color="#e8eff3", zorder=-1)
        ax.text(5.5, 3, "Coast closed", va="center", ha="center", fontsize=10)
        ax.axvline(warning, color=NAVY, dashes=(4, 3), linewidth=1.5)
        ax.set_axisbelow(True)
        ax.grid(axis="x", color="#d5e0e5", linewidth=.6)
        for y, row in zip(ys, rows):
            start, handoff, receipt = [int(row[k + "_ps"]) / 1e12 - 63 for k in ("sent", "handoff", "receipt")]
            color, marker, _ = PATHS[row["bearer"]]
            ax.plot([start, handoff], [y, y], color=WAIT, linewidth=4, solid_capstyle="butt")
            ax.plot([handoff, receipt], [y, y], color=color, linewidth=2.3)
            ax.plot(receipt, y, marker=marker, color=color, markersize=7, markeredgecolor="white", zorder=4)
            if abs(receipt - warning) < 1e-8:
                ax.plot(receipt, y, marker="o", markerfacecolor="none", markeredgecolor=NAVY,
                        markersize=14, markeredgewidth=1.5, zorder=5)
        ax.set_xlabel("Seconds since the first sample", labelpad=8)
        ax.set_ylabel("Sensor", labelpad=4)
    fig.text(.5, .025, "Each group is one scan. Symbols mark shore arrivals. The ring marks the triggering report.",
             ha="center", va="bottom", fontsize=11)
    fig.savefig(args.output, dpi=150, facecolor="white")


if __name__ == "__main__":
    main()
