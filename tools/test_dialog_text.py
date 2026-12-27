#!/usr/bin/env python3
"""Asset-free checks for the TU 1.5 localized dialog initializers."""

import struct
import tempfile
import unittest
from pathlib import Path

from dialog_text import LANGUAGES, cases, extract, initializer, string_value
from test_split import DATA, RDATA, TEXT, write_xbe
from xbe import Xbe


class DialogTextTest(unittest.TestCase):
    def setUp(self):
        self.path = Path(self.enterContext(tempfile.TemporaryDirectory())) / "test.xbe"

    def test_literal_and_translated_cases(self):
        setter = TEXT + 0x200
        # The default case uses two .rdata pointers; the other seven share a local initializer.
        default = b"\x68" + struct.pack("<I", RDATA + 4) + b"\x68" + struct.pack("<I", RDATA)
        local = (
            b"\x6a\x41\x58"              # push 'A'; pop eax
            b"\x66\x89\x45\xf0"         # title[0] = ax
            b"\x66\x89\x75\xf2\x66\x89\x75\xf4"
            b"\x84\xdb\x74\x08"         # test bl, bl; je failed
            b"\x66\xc7\x45\xf8\x42\0"   # message[0] = 'B'
            b"\xeb\x06"
            b"\x66\xc7\x45\xf8\x43\0"   # failed: message[0] = 'C'
            b"\x66\x83\x65\xfa\0"       # and word ptr [ebp - 6], 0
            b"\x66\x89\x75\xfc"
            b"\x8d\x45\xf8\x50"         # push &message[0]
            b"\x8d\x45\xf0\x50"         # push &title[0]
        )
        default += bytes((0xeb, len(local)))
        switch = b"".join(bytes((0x48, 0x74, 3 * index + len(default))) for index in reversed(range(7)))
        text = switch + default + local
        text += b"\xe8" + struct.pack("<i", setter - TEXT - len(text) - 5) + b"\xc3"
        write_xbe(self.path, text=text, rdata="T\0M\0".encode("utf-16le"))
        symbols = {"callback": {"address": TEXT, "size": len(text)}, "set": {"address": setter}}
        dialogs = {"setter": "set", "callbacks": [
            {"symbol": "callback", "switches": [{"offset": "0", "messages": ["FAILED", "PENDING"]}]},
        ]}
        lines = extract(Xbe(self.path), symbols, dialogs).splitlines()
        self.assertEqual(len(lines), 24)
        for language in LANGUAGES:
            self.assertIn(f"#define MATCHMAKING_TITLE_{language} {{ 0x0041, 0x0000, 0x0000 }}", lines)
            self.assertIn(f"#define FAILED_{language} {{ 0x0043, 0x0000, 0x0000 }}", lines)
            self.assertIn(f"#define PENDING_{language} {{ 0x0042, 0x0000, 0x0000 }}", lines)
        self.assertIn('#define MATCHMAKING_TITLE_ENGLISH L"\\x0054"', lines)
        self.assertIn('#define PENDING_ENGLISH L"\\x004d"', lines)
        symbols["set"]["address"] += 1
        with self.assertRaisesRegex(ValueError, "unexpected dialog instruction"):
            extract(Xbe(self.path), symbols, dialogs)

    def test_missing_or_truncated_text(self):
        write_xbe(self.path, rdata=b"A\0")
        xbe = Xbe(self.path)
        for address, words in ((RDATA, {}), (TEXT, {}), (-8, {-8: 65, -4: 0}), (-8, {-8: 65, -6: 0})):
            with self.subTest(address=address, words=words), self.assertRaises(ValueError):
                string_value(xbe, address, words)
        with self.assertRaisesRegex(ValueError, "unaligned"):
            string_value(xbe, RDATA + 1, {})

    def test_pointer_table_preserves_empty_translations(self):
        pointers = struct.pack("<9I", *([RDATA] * 8), RDATA + 2)
        write_xbe(self.path, rdata=b"M\0\0\0", initialized=pointers)
        symbols = {"setter": {"address": TEXT}, "messages": {"address": DATA, "section": ".data", "size": 36}}
        dialogs = {"setter": "setter", "callbacks": [], "tables": {"MESSAGES": "messages"}}
        text = extract(Xbe(self.path), symbols, dialogs)
        self.assertEqual(text.count('L"\\x004d"'), 8)
        self.assertTrue(text.endswith('L"" }\n'))
        for invalid in ({"section": ".text"}, {"size": 32}, {"address": DATA + 4}):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "language pointers"):
                extract(Xbe(self.path), dict(symbols, messages=symbols["messages"] | invalid), dialogs)

    def test_invalid_dispatch_and_loops(self):
        with self.assertRaisesRegex(ValueError, "expected language"):
            list(cases({0: (1, "ret", "")}, 0))
        for target in ("0", "0xff"):
            with self.assertRaisesRegex(ValueError, "invalid dialog branch"):
                initializer({0: (2, "jmp", target)}, 0, 0x200, False)


if __name__ == "__main__":
    unittest.main()
