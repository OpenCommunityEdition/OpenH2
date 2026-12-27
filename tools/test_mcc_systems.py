"""Check game system table layout and bounds without the original DLL."""
import struct
import unittest
from types import SimpleNamespace
from unittest.mock import patch

import mcc_systems as systems


def sample():
    data = bytearray(256)
    struct.pack_into("<10Q", data, 16, 0x1080, 0x10a0, 0, 0, 0, 0, 0, 0, 0, 0x10b0)
    data[128:133] = b"test\0"
    return SimpleNamespace(base=0x1000, data=data, offset=lambda r: r if 0 <= r < len(data) else None,
                           section=lambda name: (name, 160, 96, 96, 160))


class SystemTests(unittest.TestCase):
    def test_slots(self):
        self.assertEqual(list(systems.callbacks(sample(), 0x1010, ["test"])),
                         [(0x1010, "test", "initialize", 0x10a0), (0x1010, "test", "activation", 0x10b0)])

    def test_bad_row(self):
        with self.assertRaisesRegex(ValueError, "Invalid game system row"):
            list(systems.callbacks(sample(), 0x10f0, ["test"]))
        with self.assertRaisesRegex(ValueError, "Expected game system"):
            list(systems.callbacks(sample(), 0x1010, ["tes"]))

    def test_non_code(self):
        image = sample()
        struct.pack_into("<Q", image.data, 24, 0x1080)
        with self.assertRaisesRegex(ValueError, "Invalid callback"):
            list(systems.callbacks(image, 0x1010, ["test"]))

    def test_repeated_and_unresolved(self):
        image = sample()
        rows = list(systems.callbacks(image, 0x1010, ["test"]))
        with patch.object(systems, "functions_of", return_value={0x10a0: [(0x10a0, 0x10ad)]}):
            with patch.object(systems, "callbacks", return_value=[rows[0], rows[0]]):
                self.assertEqual(systems.system_sizes(image), {0x10a0: 13})
            with patch.object(systems, "callbacks", return_value=rows):
                with self.assertRaisesRegex(ValueError, "Unresolved game system"):
                    systems.system_sizes(image)


if __name__ == "__main__":
    unittest.main()
