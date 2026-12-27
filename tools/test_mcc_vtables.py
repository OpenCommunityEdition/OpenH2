"""Native, independent tests of the MCC virtual method inventory."""
import unittest
from types import SimpleNamespace
from unittest.mock import patch

import mcc_vtables as tables


class VirtualTableTests(unittest.TestCase):
    def test_names(self):
        self.assertEqual(tables.class_key(".?AV?$c_slot@PEAUgame@@@@"), "?$c_slot@PAUgame@@@@")
        lines = ["1000 d hand -:- ??_7c_actor@@6B@", "2000 d hand -:- ??_7c_other@@6B@",
                 "3000 d hand -:- ??_7c_other@@6B@", "4000 f hand -:- ??_7c_bad@@6B@"]
        self.assertEqual(tables.table_map(lines), {"c_actor@@": 0x1000})
        self.assertTrue(tables.third_party("hkBody@@"))
        self.assertTrue(tables.third_party("exception@std@@"))
        self.assertFalse(tables.third_party("c_actor@@"))

    def test_class_ownership(self):
        now = {1: ("c_actor@@", [10, 11]), 2: ("c_ui@@", [20, 21]),
               3: ("c_other@@", [30, 31]), 4: ("hkBody@@", [40, 41])}
        old = {"c_actor@@": (100, [101, 102]), "c_ui@@": (200, [201, 202]),
               "c_other@@": (300, [301, 302]), "hkBody@@": (400, [401, 402])}
        symbols = {101: ("actor.cpp", "?move@c_actor@@UAEXXZ"), 201: (None, "?show@c_ui@@UAEXXZ"),
                   301: ("other.cpp", "??_Gc_other@@UAEPAXI@Z"), 401: ("test.cpp", "?show@hkBody@@UAEXXZ")}
        matches = list(tables.matching_tables(now, old, symbols))
        self.assertEqual([a for a, *_ in matches], [1, 3])
        self.assertEqual(tables.asserted_methods(now, old, symbols, {10, 20, 40}), {10, 11})
        now[5] = ("c_actor@@", [50, 51])
        self.assertFalse(tables.asserted_methods(now, old, symbols, {10}))

    def test_slot_reuse(self):
        rows = [(1, "a", [1, 2, 3], 11, [11, 12, 13]), (2, "b", [1, 4], 12, [14, 12]),
                (3, "c", [5], 13, [15, 16])]
        symbols = {i: ("unit.cpp", str(i)) for i in range(11, 17)}
        self.assertEqual(tables.slot_hints(rows, set(range(1, 6)), symbols), {3: 13})

    def test_library_reuse_and_interior(self):
        image = SimpleNamespace(base=0x1000, data=(b"\xc3" + b"\xcc" * 15) * 4,
                                section=lambda name: (name, 0, 64, 64, 0))
        current = {0: ("c_actor@@", [0x1000, 0x1010, 0x1020, 0x1030]), 1: ("hkBody@@", [0x1020])}
        groups = {0x1000: [(0x1000, 0x1018)]}
        with patch("mcc_vtables.functions_of", return_value=groups):
            result = tables.bounded_methods(image, current, set(current[0][1]))
        self.assertEqual(result, {0x1000: (0x1018, "pdata"), 0x1030: (0x1031, "direct-ret")})


if __name__ == "__main__":
    unittest.main()
