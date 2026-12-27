"""Supplementary MCC naming checks independent of the executables."""
import unittest
from types import SimpleNamespace

from mcc_inventory import LiteralUsers, combine_hints, literal_hints, references


class ExtraHintsTests(unittest.TestCase):
    def test_consensus(self):
        first = {(10, 1): "text", (20, 2): "line", (30, 3): "unique"}
        second = {(10, 1): "slot", (20, 4): "slot", (40, 3): "slot"}
        self.assertEqual(combine_hints(first, second), ({10: 1}, {10: "slot+text"}))

    def test_shared_strings(self):
        current = {b"a": {1}, b"b": {1}, b"c": {2, 3}, b"d": {4}}
        vista = {b"a": {10}, b"b": {10}, b"c": {20}, b"d": {30}}
        symbols = {10: ("unit.cpp", "f"), 20: ("other.cpp", "g"), 30: (None, "h")}
        self.assertEqual(literal_hints(current, vista, symbols), {(1, 10): "string2"})

    def test_address_modes(self):
        for wide, code in [(True, "48 8d 0d f9 00 00 00"), (False, "68 00 11 00 00")]:
            data = bytes.fromhex(code) + b"\0" * (16 - len(bytes.fromhex(code))) + b"session stopped\0"
            sections = {".text": (".text", 0, 16, 16, 0), ".rdata": (".rdata", 256, 16, 16, 16)}
            image = SimpleNamespace(data=data, base=0x1000, wide=wide, section=sections.get)
            index = LiteralUsers(image)
            self.assertFalse(list(references(image, {0x1000: 0x1010}, index)))
            self.assertEqual(index.users, {b"session stopped": {0x1000}})


if __name__ == "__main__":
    unittest.main()
