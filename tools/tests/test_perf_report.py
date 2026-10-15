import json
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import perf_report  # noqa: E402


def load(name):
    with open(os.path.join(HERE, "fixtures", name), encoding="utf-8") as f:
        return json.load(f)


def row_for(table, label):
    for line in table.splitlines():
        if line.startswith("| " + label + " "):
            return line
    raise AssertionError(f"no row for {label!r} in:\n{table}")


class TableTests(unittest.TestCase):
    def test_table_from_fixture(self):
        md = perf_report.build_summary(load("current.json"), load("previous.json"))
        self.assertIn("bbbbbbb", md)
        self.assertIn("| system |", md)
        for label in ["update_cell_light", "update_grn", "↳ sense", "remove_dead_cells"]:
            row_for(md, label)
        # 16k-cell column and µs per 1k cells for update_grn (8000 us / 16 = 500)
        grn = row_for(md, "update_grn")
        self.assertIn("8000", grn)
        self.assertIn("500.0", grn)

    def test_flags_exponent_jump(self):
        md = perf_report.build_summary(load("current.json"), load("previous.json"))
        self.assertIn("⚠", row_for(md, "remove_dead_cells"), "exponent 1.0 -> 2.0 must be flagged")
        self.assertNotIn("⚠", row_for(md, "update_grn"), "+4% time is noise, not a flag")

    def test_change_vs_previous(self):
        md = perf_report.build_summary(load("current.json"), load("previous.json"))
        self.assertIn("+4%", row_for(md, "update_grn"))     # 7680 -> 8000 us at 16k

    def test_no_previous(self):
        md = perf_report.build_summary(load("current.json"), None)
        self.assertNotIn("⚠", md)
        self.assertIn("—", row_for(md, "update_grn"))


class HistoryTests(unittest.TestCase):
    def test_history_append(self):
        history = perf_report.append_history([], load("previous.json"))
        history = perf_report.append_history(history, load("current.json"))
        self.assertEqual([h["commit"] for h in history], ["aaaaaaa", "bbbbbbb"])
        self.assertEqual(history[-1]["tick_us_largest"], 8800)
        self.assertEqual(history[-1]["exponents"]["remove_dead_cells"], 2.0)

    def test_history_replaces_same_commit(self):
        history = perf_report.append_history([], load("current.json"))
        history = perf_report.append_history(history, load("current.json"))
        self.assertEqual(len(history), 1, "re-running a commit must not duplicate it")


if __name__ == "__main__":
    unittest.main()
