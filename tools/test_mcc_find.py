"""Check inference independently of game data and wibo."""

import struct
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from mcc import relocate, tls_range
from mcc_find import Search, recover


class DiscoveryTest(unittest.TestCase):
    def test_external_addends_and_local_labels(self):
        base = 0x180000000
        refs = [(0, 4, "external", None), (4, 5, "external", None),
                (8, 3, "$LN0", 8), (12, 4, "__ImageBase", None)]
        code = struct.pack("<4i", 1, 0, 0, 0)
        linked = struct.pack("<4i", 0x101 - 4, 0x100 - 9, 0x208, -0x210)
        self.assertEqual(recover(code, refs, linked, base + 0x200, base, {}), {"external": base + 0x300})
        self.assertEqual(recover(code, refs, linked, base + 0x200, base, {"external": base + 0x300}), {})
        self.assertIsNone(recover(code, refs, linked, base + 0x200, base, {"external": base + 0x301}))
        for index in (0, 4, 8, 12):
            wrong = bytearray(linked)
            wrong[index] ^= 1
            self.assertIsNone(recover(code, refs, wrong, base + 0x200, base, {}))

    def test_negative_addend_with_unsigned_result(self):
        base = 0x180000000
        target = base + 0x80000010
        for kind, fmt, result in [(1, "q", target - 2), (3, "i", 0x8000000e)]:
            code = struct.pack("<" + fmt, -2)
            linked = bytearray(code)
            relocate(linked, 0, kind, target, base, base)
            self.assertEqual(linked, struct.pack("<" + fmt.upper(), result))
            refs = [(0, kind, "field", None)]
            self.assertEqual(recover(code, refs, linked, base, base, {}), {"field": target})

    def test_tls_secrel_uses_directory_instead_of_merged_section(self):
        base = 0x180000000
        image = SimpleNamespace(base=base, data=bytearray(512), directories=0, offset=lambda rva: rva)
        self.assertIsNone(tls_range(image))
        struct.pack_into("<II", image.data, 72, 96, 40)
        struct.pack_into("<QQ", image.data, 96, base + 160, base + 300)
        tls = tls_range(image)
        self.assertEqual(tls, (base + 160, base + 300))
        raw = struct.pack("<i", -2)
        code = bytearray(raw)
        relocate(code, 0, 11, base + 208, base, base, tls=tls)
        self.assertEqual(code, struct.pack("<I", 46))
        refs = [(0, 11, "epoch", None)]
        self.assertEqual(recover(raw, refs, code, base, base, {}, tls=tls), {"epoch": base + 208})
        self.assertIsNone(recover(raw, refs, code, base, base, {}))
        self.assertIsNone(recover(raw, refs, struct.pack("<I", 138), base, base, {}, tls=tls))
        with self.assertRaisesRegex(ValueError, "outside TLS"):
            relocate(code, 0, 11, base + 300, base, base, tls=tls)
        struct.pack_into("<II", image.data, 72, 96, 12)
        with self.assertRaisesRegex(ValueError, "directory"):
            tls_range(image)

    def test_find_exact_boundaries_and_duplicates(self):
        body = bytes.fromhex("33 c0 c3")
        slot = body.ljust(16, b"\xcc")
        image = SimpleNamespace(base=0x1000, data=slot * 4, section=lambda name: (name, 0, 64, 64, 0))
        spans = {0x1000: [(0x1000, 0x1013)], 0x1020: [(0x1020, 0x1022), (0x1022, 0x1023)]}
        with patch("mcc_find.functions_of", return_value=spans):
            search = Search(image)
        self.assertEqual(list(search.find(body, [], {})), [(0x1020, {}), (0x1030, {})])
        self.assertEqual(list(search.find(body, [], {}, 0x1020, 0x1030)), [(0x1020, {})])
        self.assertFalse(list(search.find(body[:-1], [], {})))
