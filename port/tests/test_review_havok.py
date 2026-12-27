import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from review_havok import HAVOK, inventory, trace_history


class HavokInventoryTests(unittest.TestCase):
    def setUp(self):
        self.rows = [
            dict(va="10", owner=HAVOK, source="mixed.cpp", calls="20 30 40", status="matched"),
            dict(va="20", owner=HAVOK, source="body.cpp", calls="", status="pending"),
            dict(va="30", owner="game", source="mixed.cpp", calls="10", status="matched"),
        ]
        self.ranges = [dict(start="10", end="30", owner=HAVOK)]

    def test_mixed_file_and_calls_in_both_directions(self):
        owners, status, calls = inventory(self.rows, self.ranges)
        self.assertEqual(owners["mixed.cpp"], {HAVOK, "game"})
        self.assertEqual(status, {"matched": 1, "pending": 1})
        self.assertEqual([(call["caller"], call["target"], call["target_owner"]) for call in calls],
                         [("10", "30", "game"), ("10", "40", "unknown"), ("30", "10", HAVOK)])

    def test_duplicate_address_and_inconsistent_ownership(self):
        with self.assertRaisesRegex(ValueError, "duplicate"):
            inventory(self.rows + self.rows, self.ranges)
        with self.assertRaisesRegex(ValueError, "disagree"):
            inventory(self.rows, self.ranges + [dict(start="20", end="30", owner="game")])

    def test_history_includes_previous_names(self):
        files = {"body.cpp": dict(commits=[], previous_paths=[])}
        trace_history(files, "@c\nM\tbody.cpp\n@b\nR100\told.cpp\tbody.cpp\n@a\nA\told.cpp\nA\tother.cpp\n")
        self.assertEqual(files["body.cpp"]["commits"], ["c", "b", "a"])
        self.assertEqual(files["body.cpp"]["previous_paths"], ["old.cpp"])
