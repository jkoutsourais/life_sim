import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import census_plot  # noqa: E402

FIXTURE = os.path.join(HERE, "fixtures", "census.jsonl")


class CensusPlotTests(unittest.TestCase):
    def test_loads_fixture(self):
        records = census_plot.load_census(FIXTURE)
        self.assertEqual(len(records), 2, "the torn third line is skipped")
        self.assertEqual(records[1]["population"], 120)

    def test_trait_series(self):
        days, lo, mid, hi = census_plot.trait_series(census_plot.load_census(FIXTURE), "radius")
        self.assertEqual(days, [0, 0.5])
        self.assertEqual(mid, [10, 11])
        self.assertLessEqual(lo[1], mid[1])
        self.assertLessEqual(mid[1], hi[1])

    def test_clade_series_fills_missing_with_zero(self):
        series = census_plot.clade_series(census_plot.load_census(FIXTURE))
        self.assertEqual(series[1], [80, 70])
        self.assertEqual(series[2], [0, 50], "clade 2 appeared in the second census")


if __name__ == "__main__":
    unittest.main()
