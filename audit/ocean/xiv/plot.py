# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot sensor 44's paired native reports and the detector's triggering receipt."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

NAVY = "#182d3b"
WAIT = "#9caeb9"
PATHS = {"ter": ("#2e6c9e", "o", "Terrestrial"), "sat": ("#b44d26", "s", "Satellite"),
         "dtn": ("#117d73", "D", "Collection vessel")}
POLICIES = {"existing": "Existing", "coast": "Coast only", "bounded": "Bounded", "adaptive": "Adaptive"}


def read(folder, table):
    with (folder / f"{table}.csv").open() as stream:
        return list(csv.DictReader(stream))


def plot(folder, output):
    packets = read(folder, "packets")
    summary = {(r["scenario"], r["policy"]): r for r in read(folder, "summary")}
    plt.rcParams.update({"font.size": 11, "text.color": NAVY, "xtick.color": NAVY, "ytick.color": NAVY,
                         "axes.labelcolor": NAVY, "axes.edgecolor": "#cbd7dc"})
    fig, axes = plt.subplots(1, 2, figsize=(11.6, 5.7))
    fig.subplots_adjust(left=.101, right=.907, bottom=.22, top=.7, wspace=.34)
    fig.suptitle("Sensor 44 can complete the warning with its second report", y=.98, fontsize=17, weight="bold")
    handles = [Line2D([], [], lw=3, color=WAIT, label="Before handoff")]
    for color, marker, label in PATHS.values():
        handles.append(Line2D([], [], lw=2, marker=marker, color=color, label=label))
    handles.append(Line2D([], [], marker="x", color=NAVY, ls="", label="Expiry"))
    handles.append(Line2D([], [], marker="o", markersize=11, mfc="none", color=NAVY, ls="", label="Warning"))
    fig.legend(handles=handles, loc="upper center", bbox_to_anchor=(.5, .91), ncol=6, frameon=False,
               columnspacing=1.25, handletextpad=.65)
    for ax, (case, title) in zip(axes, (("CoastRestore", "A   Coast reopens after 11 s"),
                                         ("NoCoast", "B   Coast stays closed"))):
        ax.set_title(title, fontsize=13, loc="left", weight="bold", pad=15)
        ax.text(1.025, 1.075, "Warning", transform=ax.transAxes, ha="left", va="center", weight="bold")
        ax.set_xlim(0, 60)
        ax.set_ylim(-.5, 3.5)
        ax.set_xticks(range(0, 61, 10))
        ax.set_yticks(range(3, -1, -1), POLICIES.values() if ax == axes[0] else [""] * 4)
        ax.tick_params(length=0, pad=6)
        ax.set_xlabel("Seconds since sampling began at 63 s", labelpad=8)
        ax.spines[["right", "top", "left"]].set_visible(False)
        ax.set_axisbelow(True)
        ax.grid(axis="x", color="#d5e0e5", linewidth=.6)
        ax.axvspan(0, 11 if case == "CoastRestore" else 60, color="#eaf1f5", zorder=-1)
        for y, policy in zip(range(3, -1, -1), POLICIES):
            rows = [r for r in packets if r["scenario"] == case and r["policy"] == policy and r["source"] == "44"]
            if [r["scan"] for r in rows] != ["0", "1"]:
                raise ValueError(f"{case}/{policy}: incomplete sensor 44 history")
            value = summary[case, policy]["warning_delay_s"]
            warning = float(value) if value else None
            label = f"{warning:.2f} s" if value else "None"
            ax.text(61.5, y, label, ha="left", va="center", weight="bold")
            if y:
                ax.axhline(y - .5, color="#cbd7dc", lw=.65)
            triggered = False
            for row, height in zip(rows, (y + .18, y - .18)):
                sent = int(row["sent_ps"]) / 1e12 - 63
                if row["outcome"] == "queue_expiry":
                    ax.plot([sent, sent + 40], [height] * 2, color=WAIT, linewidth=4, solid_capstyle="butt")
                    ax.plot(sent + 40, height, marker="x", color=NAVY, ms=7, mew=1.7)
                    continue
                handoff, receipt = [int(row[k + "_ps"]) / 1e12 - 63 for k in ("handoff", "receipt")]
                color, marker, _ = PATHS[row["bearer"]]
                ax.plot([sent, handoff], [height] * 2, color=WAIT, linewidth=4, solid_capstyle="butt")
                ax.plot([handoff, receipt], [height] * 2, color=color, linewidth=2.3)
                ax.plot(receipt, height, marker=marker, color=color, ms=7, mec="white", zorder=4)
                if warning is not None and abs(receipt - warning) < 1e-8:
                    triggered = True
                    ax.plot(receipt, height, marker="o", mfc="none", mec=NAVY, ms=13, mew=1.5, zorder=5)
            if triggered != bool(value):
                raise ValueError(f"{case}/{policy}: warning inconsistent with sensor 44 arrivals")
    fig.text(.5, .025, "Each pair shows the first report above the second. Shading marks the coastal outage.",
             ha="center", va="bottom")
    fig.savefig(output, dpi=150, facecolor="white")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    plot(args.folder, args.output)
