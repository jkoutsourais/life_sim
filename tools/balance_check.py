"""Balance check: run the target scenario on several seeds and judge the musts + bands.

    python tools/balance_check.py [--exe PATH] [--targets balance/targets.json]
                                  [--jobs N] [--force] [--keep] [--set name=value ...]

Runs life_sim_headless once per seed, in parallel, with a lean census; computes every
must and band from the censuses (window = scenario.window, in sim days); prints a table
and exits 1 if a must fails, or a band fails while bands_enforced is true.

Skips instantly when the headless binary, the targets file and the overrides are
unchanged since the last passing run (fingerprint in <build dir>/.balance-pass).
See docs/gates/18-balance-checks.md.
"""
import argparse
import hashlib
import json
import math
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_EXE = os.path.join(ROOT, "backend", "build-release",
                           "life_sim_headless.exe" if os.name == "nt" else "life_sim_headless")
DEFAULT_TARGETS = os.path.join(ROOT, "balance", "targets.json")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from census_plot import load_census  # noqa: E402


# --------- running --------- #

def run_seed(exe, scenario, seed, out_dir, overrides):
    cmd = [exe, "--cells", str(scenario["cells"]), "--days", str(scenario["days"]), "--seed", str(seed),
           "--out", out_dir, "--census", "lean"]
    for kv in overrides:
        cmd += ["--set", kv]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    run_dirs = [os.path.join(out_dir, d) for d in os.listdir(out_dir)]
    return load_census(max(run_dirs, key=os.path.getmtime))


def run_scenario(exe, scenario, overrides=(), jobs=None, work_dir=None):
    """One list of census records per seed, in seed order."""
    seeds = scenario["seeds"]
    jobs = jobs or min(len(seeds), os.cpu_count() or 1)
    base = work_dir or tempfile.mkdtemp(prefix="life_sim_balance_")
    outs = [os.path.join(base, f"seed{s}") for s in seeds]
    for o in outs:
        os.makedirs(o, exist_ok=True)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        runs = list(pool.map(lambda so: run_seed(exe, scenario, so[0], so[1], overrides), zip(seeds, outs)))
    return runs, base


# --------- metrics --------- #

def window(records, scenario):
    lo, hi = scenario["window"]
    return [r for r in records if lo <= r["day"] <= hi]


def all_finite(records):
    def walk(v):
        if isinstance(v, dict):
            return all(walk(x) for x in v.values())
        if isinstance(v, list):
            return all(walk(x) for x in v)
        if isinstance(v, float):
            return math.isfinite(v)
        return True
    return all(walk(r) for r in records)


def seed_metrics(records, scenario):
    """Per-seed values for every band (window medians / shares)."""
    w = window(records, scenario)
    if not w:
        return None
    births = sum(r["births"]["division"] + r["births"]["mating"] for r in w)
    mating = sum(r["births"]["mating"] for r in w)
    deaths = sum(r["deaths"]["starved"] + r["deaths"]["eaten"] for r in w)
    eaten = sum(r["deaths"]["eaten"] for r in w)
    med = statistics.median
    return {
        "population": med(r["population"] for r in w),
        "radius_spread": med(r["traits"]["radius"]["p90"] - r["traits"]["radius"]["p10"] for r in w),
        "eaten_share": eaten / deaths if deaths else 0.0,
        "sexual_share": mating / births if births else 0.0,
        "clades_over_10pct": med(sum(1 for c in r["clades"] if c["count"] >= 0.1 * max(r["population"], 1)) for r in w),
        "depth_median": med(r["traits"]["depth"]["p50"] for r in w),
        "connections_median": med(r["traits"]["connections"]["p50"] for r in w),
    }


def check_musts(runs, targets):
    """[(name, value text, rule text, ok)] — every seed must pass every must."""
    sc, m = targets["scenario"], targets["musts"]
    rows = []

    finished = [bool(r) and r[-1]["day"] >= sc["days"] * 0.99 for r in runs]
    min_pop = min((x["population"] for r in runs for x in r), default=0)
    rows.append(("no extinction", f"min pop {min_pop}", f">= {m['min_population']}, all seeds finish",
                 all(finished) and min_pop >= m["min_population"]))

    rows.append(("finite numbers", "", "no NaN / inf", all(all_finite(r) for r in runs)))

    lo, hi = m["male_fraction"]
    males = [statistics.mean(x["male_fraction"] for x in window(r, sc)) if window(r, sc) else 0.0 for r in runs]
    rows.append(("both sexes", " ".join(f"{v:.2f}" for v in males), f"{lo}..{hi} each seed",
                 all(lo <= v <= hi for v in males)))

    step = m["births_every_days"]
    def births_ok(r):
        for start in range(0, int(sc["days"]), step):
            if sum(x["births"]["division"] + x["births"]["mating"] for x in r if start < x["day"] <= start + step) == 0:
                return False
        return True
    rows.append(("reproduction", "", f"births in every {step}-day stretch", all(births_ok(r) for r in runs)))

    def p90_median(r, trait):
        w = window(r, sc)
        return statistics.median(x["traits"][trait]["p90"] for x in w) if w else 0.0
    photo = [p90_median(r, "photosynthesis") for r in runs]
    feed = [p90_median(r, "feeding") for r in runs]
    rows.append(("producers exist", " ".join(f"{v:.2f}" for v in photo), f"photosynthesis p90 >= {m['photosynthesis_p90_min']}",
                 all(v >= m["photosynthesis_p90_min"] for v in photo)))
    rows.append(("eaters exist", " ".join(f"{v:.2f}" for v in feed), f"feeding p90 >= {m['feeding_p90_min']}",
                 all(v >= m["feeding_p90_min"] for v in feed)))
    return rows


def check_bands(runs, targets):
    """[(name, value, low, high, ok)] — median over seeds of each seed's window value."""
    per_seed = [seed_metrics(r, targets["scenario"]) for r in runs]
    per_seed = [p for p in per_seed if p is not None]
    rows = []
    for name, (lo, hi) in targets["bands"].items():
        if not per_seed:
            rows.append((name, None, lo, hi, False))
            continue
        value = statistics.median(p[name] for p in per_seed)
        ok = (lo is None or value >= lo) and (hi is None or value <= hi)
        rows.append((name, value, lo, hi, ok))
    return rows


def band_distance(rows):
    """Tuner score: how far outside its band each value is, relative to the band (0 = all in)."""
    total = 0.0
    for _, value, lo, hi, _ in rows:
        if value is None:
            total += 10.0
            continue
        # relative to the limit that was missed: 331 vs a floor of 500 is 34% short
        if lo is not None and value < lo:
            total += (lo - value) / max(abs(lo), 1e-6)
        if hi is not None and value > hi:
            total += (value - hi) / max(abs(hi), 1e-6)
    return total


# --------- fingerprint skip --------- #

def fingerprint(exe, targets_path, overrides):
    h = hashlib.sha256()
    for path in (exe, targets_path):
        with open(path, "rb") as f:
            h.update(f.read())
    h.update(" ".join(overrides).encode())
    return h.hexdigest()


def pass_file(exe):
    return os.path.join(os.path.dirname(os.path.abspath(exe)), ".balance-pass")


# --------- report --------- #

def fmt(v):
    return "—" if v is None else (f"{v:.3g}" if isinstance(v, float) else str(v))


def print_report(musts, bands, enforced):
    print("musts")
    for name, value, rule, ok in musts:
        print(f"  {'PASS' if ok else 'FAIL'}  {name:<16} {value:<28} {rule}")
    print(f"bands ({'enforced' if enforced else 'provisional: reported, not enforced'})")
    for name, value, lo, hi, ok in bands:
        print(f"  {'PASS' if ok else 'FAIL'}  {name:<20} {fmt(value):>8}   [{fmt(lo)}, {fmt(hi)}]")


def markdown_report(musts, bands, enforced, ok, scenario):
    lines = [f"### Balance check — {'PASS' if ok else 'FAIL'}", "",
             f"{len(scenario['seeds'])} seeds × {scenario['days']} days, window days "
             f"{scenario['window'][0]}–{scenario['window'][1]}", "",
             "| must | value | rule | |", "|---|---|---|---|"]
    for name, value, rule, passed in musts:
        lines.append(f"| {name} | {value} | {rule} | {'✅' if passed else '❌'} |")
    lines += ["", f"| band ({'enforced' if enforced else 'provisional'}) | value | range | |", "|---|---:|---|---|"]
    for name, value, lo, hi, passed in bands:
        lines.append(f"| {name} | {fmt(value)} | [{fmt(lo)}, {fmt(hi)}] | {'✅' if passed else '❌'} |")
    return "\n".join(lines) + "\n"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default=DEFAULT_EXE)
    ap.add_argument("--targets", default=DEFAULT_TARGETS)
    ap.add_argument("--jobs", type=int)
    ap.add_argument("--force", action="store_true", help="run even if nothing changed")
    ap.add_argument("--keep", action="store_true", help="keep the census files")
    ap.add_argument("--set", action="append", default=[], metavar="NAME=VALUE")
    ap.add_argument("--summary", help="also write the table as markdown here (CI run summary)")
    ap.add_argument("--history", help="append one JSON line with this check's results here")
    ap.add_argument("--commit", default="local", help="label for --history")
    args = ap.parse_args(argv)

    with open(args.targets, encoding="utf-8") as f:
        targets = json.load(f)
    fp = fingerprint(args.exe, args.targets, args.set)
    pf = pass_file(args.exe)
    if not args.force and os.path.exists(pf) and open(pf).read().strip() == fp:
        print("balance check: unchanged since the last pass — skipped")
        if args.summary:
            with open(args.summary, "a", encoding="utf-8") as f:
                f.write("### Balance check\n\nSkipped: the sim is unchanged since the last pass.\n")
        return 0

    sc = targets["scenario"]
    print(f"balance check: {len(sc['seeds'])} seeds x {sc['days']} days ...", flush=True)
    runs, work = run_scenario(args.exe, sc, args.set, args.jobs)
    musts = check_musts(runs, targets)
    bands = check_bands(runs, targets)
    enforced = targets.get("bands_enforced", True)
    print_report(musts, bands, enforced)
    if args.keep:
        print(f"censuses kept in {work}")
    else:
        shutil.rmtree(work, ignore_errors=True)

    ok = all(r[3] for r in musts) and (not enforced or all(r[4] for r in bands))
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as f:
            f.write(markdown_report(musts, bands, enforced, ok, sc))
    if args.history:
        entry = {"commit": args.commit, "passed": ok, "bands_enforced": enforced,
                 "musts": {m[0]: m[3] for m in musts}, "bands": {b[0]: b[1] for b in bands}}
        with open(args.history, "a", encoding="utf-8") as f:
            f.write(json.dumps(entry) + "\n")
    if ok:
        with open(pf, "w") as f:
            f.write(fp)
        print("balance check: PASS")
        return 0
    print("balance check: FAIL")
    return 1


if __name__ == "__main__":
    sys.exit(main())
