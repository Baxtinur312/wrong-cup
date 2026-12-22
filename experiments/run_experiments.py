#!/usr/bin/env python3
"""Reproducible experiment runner and figure generator for wrong-cup.

Calls the compiled C binary (`wrong-cup-sim`), stores raw CSV outputs in
`results/`, and generates publication-ready plots in `docs/figures/`.
"""

from __future__ import annotations

import csv
import io
import subprocess
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
BIN = ROOT / "wrong-cup-sim"
RESULTS_DIR = ROOT / "results"
FIGURES_DIR = ROOT / "docs" / "figures"


def run_sim(*args: str) -> str:
    if not BIN.exists():
        subprocess.run(["make", "-C", str(ROOT), "all"], check=True)
    proc = subprocess.run(
        [str(BIN), *args],
        check=True,
        capture_output=True,
        text=True,
    )
    return proc.stdout


def parse_csv(text: str) -> list[dict[str, str]]:
    return list(csv.DictReader(io.StringIO(text)))


def setup_style() -> None:
    plt.rcParams.update({
        "figure.facecolor": "#ffffff",
        "axes.facecolor": "#fafbfc",
        "axes.edgecolor": "#cbd5e1",
        "axes.grid": True,
        "grid.color": "#e2e8f0",
        "grid.linestyle": "--",
        "grid.alpha": 0.8,
        "font.size": 10.5,
        "axes.titlesize": 12.5,
        "axes.titleweight": "bold",
        "axes.labelsize": 11,
        "legend.frameon": True,
        "legend.facecolor": "#ffffff",
        "legend.edgecolor": "#cbd5e1",
    })


def plot_pareto(sweep_rows: list[dict[str, str]]) -> None:
    cautious = [r for r in sweep_rows if r["policy"] == "cautious_threshold"]
    risk = [r for r in sweep_rows if r["policy"] == "risk_aware_utility"]
    always = [r for r in sweep_rows if r["policy"] == "always_act"][0]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.2, 4.8), dpi=160)

    # Panel A: Independent Successes vs. Total Mistakes (Pareto frontier)
    ax1.plot(
        [int(r["incorrect"]) / 5.0 for r in cautious],
        [int(r["correct"]) / 5.0 for r in cautious],
        "-o", color="#2563eb", lw=2.2, ms=4.5, label="Cautious Threshold (sweep τ)"
    )
    ax1.plot(
        [int(r["incorrect"]) / 5.0 for r in risk],
        [int(r["correct"]) / 5.0 for r in risk],
        "-s", color="#059669", lw=2.2, ms=4.5, label="Risk-Aware Utility (sweep C_ask)"
    )
    ax1.scatter(
        [int(always["incorrect"]) / 5.0],
        [int(always["correct"]) / 5.0],
        color="#dc2626", s=110, zorder=5, marker="X", label="Always Act Baseline"
    )
    ax1.set_title("Autonomy vs. Mistake Tradeoff (500 Trials)")
    ax1.set_xlabel("Total Mistake Rate (%) — lower is safer")
    ax1.set_ylabel("Independent Success Rate (%)")
    ax1.legend(loc="lower right", fontsize=9.2)

    # Panel B: Independent Successes vs. Hot-Tea Burn Rate
    ax2.plot(
        [int(r["burns"]) / 5.0 for r in cautious],
        [int(r["correct"]) / 5.0 for r in cautious],
        "-o", color="#2563eb", lw=2.2, ms=4.5, label="Cautious Threshold (sweep τ)"
    )
    ax2.plot(
        [int(r["burns"]) / 5.0 for r in risk],
        [int(r["correct"]) / 5.0 for r in risk],
        "-s", color="#059669", lw=2.2, ms=4.5, label="Risk-Aware Utility (sweep C_ask)"
    )
    ax2.scatter(
        [int(always["burns"]) / 5.0],
        [int(always["correct"]) / 5.0],
        color="#dc2626", s=110, zorder=5, marker="X", label="Always Act Baseline"
    )
    ax2.set_title("Autonomy vs. Hot-Tea Burn Risk (500 Trials)")
    ax2.set_xlabel("Hot-Tea Burn Rate (%) — lower is safer")
    ax2.set_ylabel("Independent Success Rate (%)")
    ax2.legend(loc="lower right", fontsize=9.2)

    fig.tight_layout()
    fig.savefig(FIGURES_DIR / "pareto_tradeoff.png")
    plt.close(fig)


def plot_ablation(ablation_rows: list[dict[str, str]]) -> None:
    policies = ["always_act", "cautious_threshold", "risk_aware_utility"]
    labels = ["Always Act", "Cautious\n(τ = 0.80)", "Risk-Aware\nUtility"]

    hot = {r["policy"]: r for r in ablation_rows if r["condition"] == "hot_tea_vs_cold_water"}
    cold = {r["policy"]: r for r in ablation_rows if r["condition"] == "two_cold_drinks"}

    x = np.arange(len(policies))
    w = 0.34

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 4.6), dpi=160)

    # Panel A: Confirmation Burden (Ask Help %)
    hot_asks = [int(hot[p]["asked_help"]) / 5.0 for p in policies]
    cold_asks = [int(cold[p]["asked_help"]) / 5.0 for p in policies]
    b1 = ax1.bar(x - w / 2, hot_asks, w, color="#ea580c", label="Hot Tea vs. Cold Water")
    b2 = ax1.bar(x + w / 2, cold_asks, w, color="#0284c7", label="Two Cold Drinks (No Burn Risk)")
    ax1.bar_label(b1, fmt="%.1f%%", padding=3, fontsize=9)
    ax1.bar_label(b2, fmt="%.1f%%", padding=3, fontsize=9)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels)
    ax1.set_ylabel("Human Confirmation Rate (%)")
    ax1.set_ylim(0, max(hot_asks + cold_asks) + 12)
    ax1.set_title("Confirmation Fatigue Adapts to Hazard Level")
    ax1.legend(loc="upper right", fontsize=9)

    # Panel B: Hot-Tea Burn Mistakes vs. Independent Successes in Hot-Tea Regime
    burns = [int(hot[p]["burns"]) for p in policies]
    correct = [int(hot[p]["correct"]) for p in policies]
    b3 = ax2.bar(x - w / 2, burns, w, color="#dc2626", label="Hot-Tea Burns (count / 500)")
    b4 = ax2.bar(x + w / 2, correct, w, color="#16a34a", label="Autonomous Correct (count / 500)")
    ax2.bar_label(b3, padding=3, fontsize=9)
    ax2.bar_label(b4, padding=3, fontsize=9)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels)
    ax2.set_ylabel("Trials out of 500")
    ax2.set_ylim(0, max(correct) + 65)
    ax2.set_title("Hot-Tea Safety vs. Autonomous Success")
    ax2.legend(loc="upper right", fontsize=9)

    fig.tight_layout()
    fig.savefig(FIGURES_DIR / "risk_ablation.png")
    plt.close(fig)


def plot_benchmark_48() -> None:
    text = run_sim("benchmark")
    (RESULTS_DIR / "benchmark_48.txt").write_text(text, encoding="utf-8")

    # Parse table rows directly from CLI output
    rows: list[tuple[str, int, int, int, int]] = []
    for line in text.splitlines():
        if "|" in line and not line.startswith("Policy") and not line.startswith("---"):
            parts = [p.strip() for p in line.split("|")]
            if len(parts) >= 6:
                rows.append((
                    parts[0],
                    int(parts[1]),
                    int(parts[2]),
                    int(parts[3]),
                    int(parts[4]),
                ))

    pretty = {
        "always_act": "Always Act",
        "cautious_threshold": "Cautious (τ=0.80)",
        "risk_aware_utility": "Risk-Aware Utility",
    }
    names = [pretty.get(r[0], r[0]) for r in rows]
    correct = np.array([r[1] for r in rows])
    cold_wrong = np.array([r[2] - r[3] for r in rows])
    burns = np.array([r[3] for r in rows])
    asked = np.array([r[4] for r in rows])

    x = np.arange(len(rows))
    fig, ax = plt.subplots(figsize=(8.6, 4.6), dpi=160)
    w = 0.52
    ax.bar(x, correct, w, label="Autonomous Correct", color="#16a34a")
    ax.bar(x, asked, w, bottom=correct, label="Asked Human (Safe Pause)", color="#3b82f6")
    ax.bar(x, cold_wrong, w, bottom=correct + asked, label="Wrong Cold Cup", color="#f59e0b")
    ax.bar(x, burns, w, bottom=correct + asked + cold_wrong, label="Hot-Tea Burn Error", color="#dc2626")

    for i in range(len(rows)):
        ax.text(x[i], correct[i] / 2, str(correct[i]), ha="center", va="center", color="white", fontweight="bold")
        if asked[i] > 0:
            ax.text(x[i], correct[i] + asked[i] / 2, str(asked[i]), ha="center", va="center", color="white", fontweight="bold")
        if burns[i] > 0:
            ax.text(x[i], correct[i] + asked[i] + cold_wrong[i] + burns[i] / 2,
                    f"{burns[i]} burns", ha="center", va="center", color="white", fontsize=8.5, fontweight="bold")

    ax.set_xticks(x)
    ax.set_xticklabels(names)
    ax.set_ylim(0, 54)
    ax.set_ylabel("Scenarios (out of 48)")
    ax.set_title("48-Scenario Structured Benchmark: Outcome Breakdown")
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.13), ncol=4, fontsize=9)

    fig.tight_layout()
    fig.savefig(FIGURES_DIR / "benchmark_48.png", bbox_inches="tight")
    plt.close(fig)


def main() -> int:
    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    FIGURES_DIR.mkdir(parents=True, exist_ok=True)
    setup_style()

    sweep_text = run_sim("sweep-csv")
    (RESULTS_DIR / "sweep_500.csv").write_text(sweep_text, encoding="utf-8")
    sweep_rows = parse_csv(sweep_text)

    ablation_text = run_sim("ablation-csv")
    (RESULTS_DIR / "ablation_500.csv").write_text(ablation_text, encoding="utf-8")
    ablation_rows = parse_csv(ablation_text)

    plot_benchmark_48()
    plot_pareto(sweep_rows)
    plot_ablation(ablation_rows)

    print(f"Generated CSVs in {RESULTS_DIR} and 3 figures in {FIGURES_DIR}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
