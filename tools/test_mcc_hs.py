"""Check the HS registry parser without either game executable."""
import struct
import unittest
from types import SimpleNamespace
from unittest.mock import patch

import mcc_hs as hs


def sample(wide):
    data = bytearray(256)
    word = "Q" if wide else "I"
    struct.pack_into("<I", data, 8, 1)
    struct.pack_into("<" + word, data, 16, 0x1020)
    struct.pack_into("<" + word * 7 + "3H", data, 32, 4, 0x1080, 0, 0x10a0, 0x10b0, 0, 0, 2, 5, 6)
    data[128:130] = b"+\0"
    return SimpleNamespace(base=0x1000, wide=wide, data=data, offset=lambda r: r if 0 <= r < 256 else None,
                           section=lambda name: (name, 160, 96, 96, 160))


class ScriptTests(unittest.TestCase):
    def test_layout(self):
        for image in (sample(False), sample(True)):
            self.assertEqual(list(hs.definitions(image, 0x1010, 0x1008)),
                             [hs.Definition("+", 4, (5, 6), 0x10a0, 0x10b0)])

    def test_invalid_target(self):
        image = sample(True)
        struct.pack_into("<Q", image.data, 56, 0x1050)
        with self.assertRaisesRegex(ValueError, "Invalid HS callback"):
            list(hs.definitions(image, 0x1010, 0x1008))

    def test_repeated_and_missing_callbacks(self):
        image = sample(True)
        rows = [hs.Definition("a", 1, (), 0x10a0, 0), hs.Definition("b", 1, (), 0x10a0, 0x10b0)]
        with patch("mcc_hs.functions_of", return_value={0x10a0: [(0x10a0, 0x10a9)]}):
            self.assertEqual(hs.callback_sizes(image, rows[:1]), {0x10a0: 9})
            with self.assertRaisesRegex(ValueError, "Unresolved HS"):
                hs.callback_sizes(image, rows)

    def test_overloads_and_shared_slots(self):
        a = hs.Definition("fn", 1, (2,), 1, 2)
        b = hs.Definition("fn", 1, (3,), 1, 3)
        old_a = hs.Definition("fn", 1, (2,), 11, 12)
        old_b = hs.Definition("fn", 1, (3,), 11, 12)
        self.assertEqual(hs.callback_hints([a, b], [old_b, old_a]), {1: 11})
        self.assertEqual(hs.callback_hints([a], [old_b]), {})


if __name__ == "__main__":
    unittest.main()
