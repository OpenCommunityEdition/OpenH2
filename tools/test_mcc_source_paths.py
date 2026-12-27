"""Source evidence in calls with and without an assertion line."""
import unittest
from types import SimpleNamespace

from pe64_survey import assertions_64


class FileReferenceTest(unittest.TestCase):
    def test_nonargument_and_assertion_paths(self):
        # lea rax, [0x1100]; lea rdx, [0x1110]; mov r8d, 25; call 0x1020
        code = bytes.fromhex("48 8d 05 f9 00 00 00 48 8d 15 02 01 00 00 41 b8 19 00 00 00 e8 07 00 00 00")
        names = {0x1100: "original/source/widget.h", 0x1110: "original/source/screen.cpp"}
        image = SimpleNamespace(data=code, base=0x1000, offset=lambda rva: rva, text=names.get)
        groups = {0x1000: [(0x1000, 0x1000 + len(code))]}
        paths = {}
        old = list(assertions_64(image, groups))
        self.assertEqual(old, [(0x1000, 0x1014, names[0x1110], 25, "")])
        self.assertEqual(list(assertions_64(image, groups, paths)), old)
        self.assertEqual(paths, {0x1000: set(names.values())})


if __name__ == "__main__":
    unittest.main()
