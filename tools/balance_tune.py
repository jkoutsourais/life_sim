"""Balance tuner: random search over the knobs in balance/knobs.json, scored against
the bands in balance/targets.json.

    python tools/balance_tune.py [--trials 40] [--days 150] [--seeds 3] [--jobs N]
                                 [--knobs feed_rate,size_ref,...] [--seed 0] [--verify 5]

Each trial samples every chosen knob, runs `--seeds` short headless runs (in parallel
with other trials, up to --jobs processes), and scores the result: distance outside the
bands (0 = every band met) + 100 per failed must. Prints the best trials and writes all
of them to backend/build-release/tune_results.json. You pick one, put its values into
the code defaults, and re-run balance_check.py on the full scenario.
"""
import argparse
import json
import math
import os
import random
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import balance_check as bc  # noqa: E402

KNOBS = os.path.join(bc.ROOT, "balance", "knobs.json")


def sample(spec, rng):
    if "choice" in spec:
        return rng.choice(spec["choice"])
    lo, hi = spec["range"]
    if spec.get("log"):
        return math.exp(rng.uniform(math.log(lo), math.log(hi)))
    return rng.uniform(lo, hi)


def score(runs, targets):
    musts = bc.check_musts(runs, targets)
    bands = bc.check_bands(runs, targets)
    failed = sum(1 for m in musts if not m[3])
    return bc.band_distance(bands) + 100.0 * failed, musts, bands


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default=bc.DEFAULT_EXE)
    ap.add_argument("--targets", default=bc.DEFAULT_TARGETS)
    ap.add_argument("--trials", type=int, default=40)
    ap.add_argument("--days", type=float, default=150)
    ap.add_argument("--seeds", type=int, default=3)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--knobs", help="comma-separated subset of balance/knobs.json")
    ap.add_argument("--seed", type=int, default=0, help="for the random search itself")
    ap.add_argument("--verify", type=int, default=5, help="re-run the best N on the full scenario (0 = skip)")
    args = ap.parse_args(argv)

    with open(args.targets, encoding="utf-8") as f:
        targets = json.load(f)
    with open(KNOBS, encoding="utf-8") as f:
        knobs = json.load(f)["knobs"]
    if args.knobs:
        knobs = {k: knobs[k] for k in args.knobs.split(",")}

    # short scenario: same cells, fewer days and seeds; window skips the early crash
    sc = dict(targets["scenario"], days=args.days, seeds=list(range(101, 101 + args.seeds)),
              window=[min(50, args.days / 3), args.days])
    short_targets = dict(targets, scenario=sc)

    rng = random.Random(args.seed)
    trials = [{k: sample(v, rng) for k, v in knobs.items()} for _ in range(args.trials)]
    work = tempfile.mkdtemp(prefix="life_sim_tune_")
    jobs = [(t, s) for t in range(len(trials)) for s in sc["seeds"]]

    def run_one(job):
        t, s = job
        out = os.path.join(work, f"t{t}_s{s}")
        os.makedirs(out, exist_ok=True)
        overrides = [f"{k}={v:.6g}" for k, v in trials[t].items()]
        try:
            return job, bc.run_seed(args.exe, sc, s, out, overrides)
        except subprocess.CalledProcessError:
            return job, []

    print(f"tuning: {len(trials)} trials x {len(sc['seeds'])} seeds x {args.days:g} days on {args.jobs} processes ...",
          flush=True)
    results = {}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for done, ((t, s), records) in enumerate(pool.map(run_one, jobs), start=1):
            results.setdefault(t, []).append(records)
            if done % max(1, len(jobs) // 10) == 0:
                print(f"  {done}/{len(jobs)} runs", flush=True)
    shutil.rmtree(work, ignore_errors=True)

    scored = []
    for t, knob_values in enumerate(trials):
        s, musts, bands = score(results[t], short_targets)
        scored.append({"score": s, "knobs": knob_values,
                       "bands": {b[0]: b[1] for b in bands},
                       "failed_musts": [m[0] for m in musts if not m[3]]})
    scored.sort(key=lambda r: r["score"])

    print("\nbest trials (score 0 = every band met):")
    for rank, r in enumerate(scored[:5], start=1):
        knob_text = "  ".join(f"{k}={v:.3g}" for k, v in r["knobs"].items())
        band_text = "  ".join(f"{k}={bc.fmt(v)}" for k, v in r["bands"].items())
        fails = f"  FAILED MUSTS: {', '.join(r['failed_musts'])}" if r["failed_musts"] else ""
        print(f"{rank}. score {r['score']:.3f}{fails}\n   knobs: {knob_text}\n   bands: {band_text}")

    # --------- stage 2: the best few on the FULL scenario (long runs catch late crashes) --------- #
    verified = []
    if args.verify > 0:
        full = targets["scenario"]
        top = scored[:args.verify]
        print(f"\nverifying the top {len(top)} on the full scenario: {len(full['seeds'])} seeds x {full['days']} days ...",
              flush=True)
        work = tempfile.mkdtemp(prefix="life_sim_verify_")
        vjobs = [(c, s) for c in range(len(top)) for s in full["seeds"]]

        def run_full(job):
            c, s = job
            out = os.path.join(work, f"c{c}_s{s}")
            os.makedirs(out, exist_ok=True)
            overrides = [f"{k}={v:.6g}" for k, v in top[c]["knobs"].items()]
            try:
                return job, bc.run_seed(args.exe, full, s, out, overrides)
            except subprocess.CalledProcessError:
                return job, []

        full_runs = {}
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for (c, s), records in pool.map(run_full, vjobs):
                full_runs.setdefault(c, []).append(records)
        shutil.rmtree(work, ignore_errors=True)

        for c, cand in enumerate(top):
            s, musts, bands = score(full_runs[c], targets)
            verified.append({"score": s, "knobs": cand["knobs"], "short_score": cand["score"],
                             "bands": {b[0]: b[1] for b in bands},
                             "failed_musts": [m[0] for m in musts if not m[3]],
                             "musts": {m[0]: m[1] for m in musts}})
        verified.sort(key=lambda r: (len(r["failed_musts"]), r["score"]))

        print("\nverified on the full scenario (musts first, then distance to the bands):")
        for rank, r in enumerate(verified, start=1):
            knob_text = "  ".join(f"{k}={v:.3g}" for k, v in r["knobs"].items())
            band_text = "  ".join(f"{k}={bc.fmt(v)}" for k, v in r["bands"].items())
            fails = ", ".join(r["failed_musts"]) or "none"
            print(f"{rank}. score {r['score']:.3f}  failed musts: {fails}\n   knobs: {knob_text}\n   bands: {band_text}")

    out_path = os.path.join(os.path.dirname(os.path.abspath(args.exe)), "tune_results.json")
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"short": scored, "verified": verified}, f, indent=1)
    print(f"\nall trials: {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
