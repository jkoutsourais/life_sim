"""Charts from a census run.

    python tools/census_plot.py <run folder>   (contains census.jsonl)

Writes into the run folder:
    population.png   population, births by kind, deaths by cause
    traits.png       median + 10-90% band of each trait over time
    clades.png       stacked area of the top clades' counts
"""
import json
import os
import sys


def load_census(path):
    """All censuses in a run (folder or census.jsonl path), oldest first. Skips a torn last line."""
    if os.path.isdir(path):
        path = os.path.join(path, "census.jsonl")
    records = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                records.append(json.loads(line))
            except json.JSONDecodeError:
                break   # an unfinished line at the end of a live run
    return records


def trait_series(records, trait):
    """(days, p10, p50, p90) for one trait."""
    days = [r["day"] for r in records]
    t = [r["traits"][trait] for r in records]
    return days, [x["p10"] for x in t], [x["p50"] for x in t], [x["p90"] for x in t]


def clade_series(records, top=10):
    """{clade id: [count per census]} for the clades that were ever among the biggest."""
    totals = {}
    for r in records:
        for c in r["clades"]:
            totals[c["id"]] = totals.get(c["id"], 0) + c["count"]
    keep = sorted(totals, key=totals.get, reverse=True)[:top]
    series = {cid: [] for cid in keep}
    for r in records:
        counts = {c["id"]: c["count"] for c in r["clades"]}
        for cid in keep:
            series[cid].append(counts.get(cid, 0))
    return series


def plot(run_dir):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    records = load_census(run_dir)
    if len(records) < 2:
        print("need at least two censuses")
        return
    days = [r["day"] for r in records]

    fig, (a, b) = plt.subplots(2, 1, figsize=(8, 6), sharex=True)
    a.plot(days, [r["population"] for r in records], color="black")
    a.set_ylabel("population")
    a.grid(alpha=0.3)
    for key, colour in (("division", "tab:green"), ("mating", "tab:purple")):
        b.plot(days, [r["births"][key] for r in records], label=f"born by {key}", color=colour)
    for key, colour in (("starved", "tab:grey"), ("eaten", "tab:red")):
        b.plot(days, [r["deaths"][key] for r in records], label=f"died {key}", color=colour, linestyle="--")
    b.set_xlabel("day")
    b.set_ylabel("per half day")
    b.legend(fontsize=8)
    b.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(os.path.join(run_dir, "population.png"), dpi=120)
    plt.close(fig)

    traits = list(records[0]["traits"].keys())
    cols = 3
    rows = (len(traits) + cols - 1) // cols
    fig, axes = plt.subplots(rows, cols, figsize=(11, 2.2 * rows), sharex=True)
    for ax, trait in zip(axes.flat, traits):
        d, lo, mid, hi = trait_series(records, trait)
        ax.fill_between(d, lo, hi, alpha=0.25)
        ax.plot(d, mid)
        ax.set_title(trait, fontsize=9)
        ax.grid(alpha=0.3)
    for ax in list(axes.flat)[len(traits):]:
        ax.axis("off")
    fig.tight_layout()
    fig.savefig(os.path.join(run_dir, "traits.png"), dpi=120)
    plt.close(fig)

    series = clade_series(records)
    if series:
        fig, ax = plt.subplots(figsize=(8, 4))
        ax.stackplot(days, list(series.values()), labels=[f"clade {c}" for c in series])
        ax.set_xlabel("day")
        ax.set_ylabel("cells")
        ax.legend(fontsize=7, loc="upper left")
        fig.tight_layout()
        fig.savefig(os.path.join(run_dir, "clades.png"), dpi=120)
        plt.close(fig)
    print(f"wrote charts to {run_dir}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    plot(sys.argv[1])
