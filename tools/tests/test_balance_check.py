import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import balance_check as bc  # noqa: E402

TARGETS = {
    "scenario": {"cells": 100, "days": 100, "seeds": [1, 2, 3], "window": [20, 100]},
    "musts": {"min_population": 20, "male_fraction": [0.1, 0.9], "births_every_days": 50,
              "photosynthesis_p90_min": 0.3, "feeding_p90_min": 0.1},
    "bands_enforced": True,
    "bands": {"population": [100, 500], "radius_spread": [6, None], "eaten_share": [0.1, 0.4],
              "sexual_share": [0.1, None], "clades_over_10pct": [2, None], "depth_median": [None, 0.5],
              "connections_median": [10, 80]},
}


def stat(p10, p50, p90):
    return {"mean": p50, "p10": p10, "p50": p50, "p90": p90}


def record(day, pop=200, male=0.5, div=10, mate=2, starved=8, eaten=2, spread=8.0):
    return {
        "day": day, "population": pop, "male_fraction": male,
        "births": {"division": div, "mating": mate}, "deaths": {"starved": starved, "eaten": eaten},
        "traits": {
            "radius": stat(10 - spread / 2, 10, 10 + spread / 2),
            "photosynthesis": stat(0.2, 0.5, 0.8), "feeding": stat(0.0, 0.1, 0.3),
            "depth": stat(0.0, 0.1, 0.3), "connections": stat(20, 30, 40),
        },
        "clades": [{"id": 1, "count": pop // 2}, {"id": 2, "count": pop // 3}],
    }


def run(**kw):
    return [record(0.5 * k, **kw) for k in range(0, 201)]   # days 0..100, every half day


class MustTests(unittest.TestCase):
    def test_musts_from_fixture(self):
        rows = {r[0]: r[3] for r in bc.check_musts([run(), run(), run()], TARGETS)}
        self.assertTrue(all(rows.values()), rows)

    def test_extinction_fails(self):
        short = run()[:50]   # stopped on day 25
        rows = {r[0]: r[3] for r in bc.check_musts([run(), short, run()], TARGETS)}
        self.assertFalse(rows["no extinction"])

    def test_one_sex_fails(self):
        rows = {r[0]: r[3] for r in bc.check_musts([run(), run(male=1.0), run()], TARGETS)}
        self.assertFalse(rows["both sexes"])

    def test_no_births_stretch_fails(self):
        r = run()
        for x in r:
            if 50 < x["day"] <= 100:
                x["births"] = {"division": 0, "mating": 0}
        rows = {row[0]: row[3] for row in bc.check_musts([run(), r, run()], TARGETS)}
        self.assertFalse(rows["reproduction"])

    def test_nan_fails(self):
        r = run()
        r[10]["traits"]["radius"]["p50"] = float("nan")
        rows = {row[0]: row[3] for row in bc.check_musts([r, run(), run()], TARGETS)}
        self.assertFalse(rows["finite numbers"])


class BandTests(unittest.TestCase):
    def test_bands_median_of_seeds(self):
        runs = [run(pop=150), run(pop=300), run(pop=900)]   # median seed: 300
        rows = {r[0]: r for r in bc.check_bands(runs, TARGETS)}
        self.assertEqual(rows["population"][1], 300)
        self.assertTrue(rows["population"][4])
        self.assertAlmostEqual(rows["eaten_share"][1], 0.2)
        self.assertAlmostEqual(rows["sexual_share"][1], 2 / 12)
        self.assertEqual(rows["clades_over_10pct"][1], 2)

    def test_out_of_band_fails_and_scores(self):
        runs = [run(spread=2.0)] * 3
        rows = bc.check_bands(runs, TARGETS)
        spread = [r for r in rows if r[0] == "radius_spread"][0]
        self.assertFalse(spread[4])
        self.assertGreater(bc.band_distance(rows), 0.0)
        self.assertAlmostEqual(bc.band_distance([("population", 250, 500, 6000, False)]), 0.5,
                               msg="shortfall measured against the floor that was missed")
        self.assertEqual(bc.band_distance(bc.check_bands([run()] * 3, TARGETS)), 0.0)


class SummaryTests(unittest.TestCase):
    def test_markdown_summary(self):
        runs = [run(), run(), run()]
        md = bc.markdown_report(bc.check_musts(runs, TARGETS), bc.check_bands(runs, TARGETS), True, True,
                                TARGETS["scenario"])
        self.assertIn("Balance check — PASS", md)
        self.assertIn("| no extinction |", md)
        self.assertIn("| population | 200 |", md)


class FingerprintTests(unittest.TestCase):
    def test_fingerprint_skip(self):
        with tempfile.TemporaryDirectory() as d:
            exe = os.path.join(d, "exe")
            targets = os.path.join(d, "targets.json")
            for p, text in ((exe, "binary v1"), (targets, "{}")):
                with open(p, "w") as f:
                    f.write(text)
            a = bc.fingerprint(exe, targets, [])
            self.assertEqual(a, bc.fingerprint(exe, targets, []), "unchanged inputs -> same fingerprint")
            self.assertNotEqual(a, bc.fingerprint(exe, targets, ["feed_rate=0.2"]))
            with open(exe, "w") as f:
                f.write("binary v2")
            self.assertNotEqual(a, bc.fingerprint(exe, targets, []), "rebuilt sim -> run again")


if __name__ == "__main__":
    unittest.main()
