"""Does this push need the full balance check?  Prints "yes" or "no".

    python tools/balance_needed.py --base <sha> --head <sha>

Yes when any of:
  - LIFE_SIM_BALANCE=1 is set (forced),
  - a pushed commit's message contains "[balance]",
  - the push closes a gate: a docs/gates/*.md line becomes "Status: passed ...".
A base of all zeros / empty means a new branch: every commit not yet on a remote counts.
Used by .githooks/pre-push and the CI balance job, so both follow one rule.
"""
import argparse
import os
import subprocess
import sys

ZERO = "0" * 40


def needed(messages, gate_diff_lines, forced):
    if forced:
        return True
    if any("[balance]" in m for m in messages):
        return True
    return any(line.startswith("+Status: passed") for line in gate_diff_lines)


def git(*args):
    return subprocess.run(["git", *args], check=True, capture_output=True, text=True, encoding="utf-8").stdout


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="")
    ap.add_argument("--head", default="HEAD")
    args = ap.parse_args(argv)

    forced = os.environ.get("LIFE_SIM_BALANCE", "") == "1"
    if args.base in ("", ZERO):
        rev_range = [args.head, "--not", "--remotes"]
        diff_base = None
    else:
        rev_range = [f"{args.base}..{args.head}"]
        diff_base = args.base

    messages = [m for m in git("log", "--format=%B%x00", *rev_range).split("\x00") if m.strip()]
    if diff_base:
        diff = git("diff", f"{diff_base}..{args.head}", "--", "docs/gates")
    else:
        commits = git("rev-list", *rev_range).split()
        diff = git("show", "--format=", *commits, "--", "docs/gates") if commits else ""

    print("yes" if needed(messages, diff.splitlines(), forced) else "no")
    return 0


if __name__ == "__main__":
    sys.exit(main())
