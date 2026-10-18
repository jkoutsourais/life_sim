"""Per-commit performance report (docs/gates/01b-perf-report.md).

Turns life_sim_bench JSON into a short markdown summary + charts, and keeps a
history across commits.

    python tools/perf_report.py --current results.json [--previous latest.json]
        [--history history.json] [--summary summary.md] [--charts DIR]
"""
import argparse
import json
import os

EXPONENT_JUMP = 0.3   # growth exponent rise that counts as a real complexity change
MIN_FLAG_US = 5.0     # systems this fast even at the largest size are noise: never flagged


# --------- FORMATTING --------- //

def fmt_us(v):
    return f"{v:.0f}" if v >= 100 else f"{v:.1f}"


def short_label(system):
    name = system["name"]
    return "↳ " + name.split(":", 1)[1] if system["parent"] else name


def by_name(results):
    return {s["name"]: s for s in results["systems"]} if results else {}


def compare_index(current, previous):
    """Indices (into current, previous) of the largest population size both runs measured,
    so the change column is like-for-like even when the bench sizes change."""
    if not previous:
        return None
    common = set(current["sizes"]) & set(previous["sizes"])
    if not common:
        return None
    n = max(common)
    return current["sizes"].index(n), previous["sizes"].index(n)


def pct_change(cur, prev):
    if prev is None or prev <= 0:
        return "—"
    return f"{(cur - prev) / prev * 100:+.0f}%"


# --------- SUMMARY --------- //

def build_summary(current, previous):
    sizes = current["sizes"]
    largest = sizes[-1]
    prev_systems = by_name(previous)
    idx = compare_index(current, previous)

    tick_us = current["tick"]["median_us"][-1]
    prev_tick = previous["tick"]["median_us"][idx[1]] if idx else None
    cur_tick_cmp = current["tick"]["median_us"][idx[0]] if idx else tick_us
    lines = [
        f"### life_sim perf — `{current['commit']}`",
        "",
        f"tick @ {largest} cells: **{tick_us / 1000:.2f} ms** · "
        f"growth **N^{current['tick']['exponent']:.2f}** · "
        f"vs previous {pct_change(cur_tick_cmp, prev_tick)}"
        + (f" (at {current['sizes'][idx[0]]} cells)" if idx and current['sizes'][idx[0]] != largest else ""),
        "",
        "| system | " + " | ".join(f"{n} cells" for n in sizes) + " | µs / 1k cells | growth | Δ vs prev |",
        "|---|" + "---:|" * len(sizes) + "---:|---:|---:|",
    ]

    flagged = False
    for system in current["systems"]:
        us = system["median_us"]
        prev = prev_systems.get(system["name"])
        growth = f"{system['exponent']:.2f}"
        if prev and us[-1] >= MIN_FLAG_US and system["exponent"] - prev["exponent"] > EXPONENT_JUMP:
            growth += f" ⚠ (was {prev['exponent']:.2f})"
            flagged = True
        cells = " | ".join(fmt_us(v) for v in us)
        per_1k = us[-1] / (largest / 1000)
        delta = pct_change(us[idx[0]], prev["median_us"][idx[1]]) if (prev and idx) else "—"
        lines.append(f"| {short_label(system)} | {cells} | {per_1k:.1f} | {growth} | {delta} |")

    lines.append("")
    legend = "Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%."
    if flagged:
        legend += f" ⚠ = growth rose by more than {EXPONENT_JUMP} — a real complexity change."
    lines.append(legend)
    return "\n".join(lines) + "\n"


# --------- HISTORY --------- //

def append_history(history, current):
    entry = {
        "commit": current["commit"],
        "largest_cells": current["sizes"][-1],
        "tick_us_largest": current["tick"]["median_us"][-1],
        "tick_exponent": current["tick"]["exponent"],
        "exponents": {s["name"]: s["exponent"] for s in current["systems"]},
        "largest_us": {s["name"]: s["median_us"][-1] for s in current["systems"]},
    }
    history = [h for h in history if h["commit"] != entry["commit"]]
    history.append(entry)
    return history


# --------- CHARTS --------- //

def plot_scaling(current, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, ax = plt.subplots(figsize=(7, 4.5))
    sizes = current["sizes"]
    ax.plot(sizes, current["tick"]["median_us"], "k-o", linewidth=2, label=f"tick (N^{current['tick']['exponent']:.2f})")
    for s in current["systems"]:
        if s["parent"]:
            continue
        ax.plot(sizes, s["median_us"], "-o", label=f"{s['name']} (N^{s['exponent']:.2f})")
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xlabel("cells")
    ax.set_ylabel("median µs / tick")
    ax.set_title(f"cost vs population — {current['commit']}")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)


def plot_history(history, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    commits = [h["commit"][:7] for h in history]
    x = range(len(history))
    fig, (top, bottom) = plt.subplots(2, 1, figsize=(8, 6), sharex=True)

    top.plot(x, [h["tick_us_largest"] / 1000 for h in history], "k-o")
    top.set_ylabel(f"tick ms @ {history[-1]['largest_cells']} cells")
    top.grid(True, alpha=0.3)

    top_level = [n for n in history[-1]["exponents"] if ":" not in n]
    for name in top_level:
        bottom.plot(x, [h["exponents"].get(name, float("nan")) for h in history], "-o", label=name)
    bottom.set_ylabel("growth exponent")
    bottom.axhline(1.0, color="gray", linewidth=0.8, linestyle="--")
    bottom.grid(True, alpha=0.3)
    bottom.legend(fontsize=7)
    bottom.set_xticks(list(x))
    bottom.set_xticklabels(commits, rotation=45, ha="right", fontsize=7)

    fig.suptitle("life_sim perf history")
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)


# --------- CLI --------- //

def read_json(path, default=None):
    if not path or not os.path.exists(path):
        return default
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--current", required=True)
    parser.add_argument("--previous")
    parser.add_argument("--history")
    parser.add_argument("--summary")
    parser.add_argument("--charts")
    args = parser.parse_args()

    current = read_json(args.current)
    previous = read_json(args.previous)

    summary = build_summary(current, previous)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as f:   # append: GITHUB_STEP_SUMMARY may hold more
            f.write(summary)
    else:
        print(summary)

    history = None
    if args.history:
        history = append_history(read_json(args.history, []), current)
        with open(args.history, "w", encoding="utf-8") as f:
            json.dump(history, f, indent=1)

    if args.charts:
        os.makedirs(args.charts, exist_ok=True)
        plot_scaling(current, os.path.join(args.charts, "scaling.png"))
        if history:
            plot_history(history, os.path.join(args.charts, "history.png"))


if __name__ == "__main__":
    main()
