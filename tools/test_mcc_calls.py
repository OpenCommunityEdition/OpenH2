"""Tests for the additional original functions identified through direct calls."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import mcc_calls


class CallInventoryTest(unittest.TestCase):
    def test_owner_must_be_one_existing_game_source_unit(self):
        with tempfile.TemporaryDirectory() as root:
            source = Path(root)
            (source / "one.cpp").touch()
            symbols = [("one.cpp", "?get@item@@QAEXXZ"), ("one.cpp", "?get@item@@QAEXH@Z"),
                       ("one.cpp", "?run@@YAXXZ"), ("two.cpp", "?run@@YAXH@Z"),
                       ("two.cpp", "?missing@@YAXXZ"), ("one.cpp", "??0item@@QAE@XZ"),
                       (None, "?lib@@YAXXZ")]
            self.assertEqual(mcc_calls.game_names(symbols, source), {"?get@item"})

    def test_qualified_call_targets_and_tail_jumps_only(self):
        lines = [f"{i:x} - f ?f{i}@@YAXXZ" for i in range(1, 9)]
        lines.extend(["7 - f ?different@@YAXXZ", "9 - d ?f9@@YAXXZ"])
        refs = [(0, 0, "call", i) for i in (1, 3, 4, 5, 7, 8, 9)]
        refs.extend([(0, 0, "jmp", 2), (0, 0, "lea", 6)])
        with patch("mcc_calls.game_names", return_value={f"?f{i}" for i in range(1, 8)}), \
                patch("mcc_calls.vista_symbols", return_value={}), \
                patch("mcc_calls.references", return_value=refs), \
                patch("mcc_calls.functions_of", return_value={1: [(1, 3), (8, 12)]}), \
                patch("mcc_calls.method_bounds", return_value=[(1, (12, "pdata")), (2, (5, "direct-ret"))]) as bounds:
            sizes = mcc_calls.call_sizes(None, lines, {3: 7}, {4: 5})
        self.assertEqual(bounds.call_args.args[2], {1, 2, 5})
        self.assertEqual(sizes, {1: 6, 2: 3})
