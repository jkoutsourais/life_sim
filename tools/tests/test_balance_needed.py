import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import balance_needed as bn  # noqa: E402


class NeededTests(unittest.TestCase):
    def test_ordinary_push_skips(self):
        self.assertFalse(bn.needed(["Tweak sidebar"], ["+Status: built — tests green"], False))

    def test_forced(self):
        self.assertTrue(bn.needed([], [], True))

    def test_balance_tag(self):
        self.assertTrue(bn.needed(["Retune feeding [balance]"], [], False))

    def test_gate_close(self):
        self.assertTrue(bn.needed(["Gate 14 passed"], ["-Status: built", "+Status: passed (2026-10-18)"], False))

    def test_removed_passed_line_does_not_count(self):
        self.assertFalse(bn.needed([], ["-Status: passed (old)"], False))


if __name__ == "__main__":
    unittest.main()
