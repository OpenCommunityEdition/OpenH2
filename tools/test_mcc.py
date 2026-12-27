"""Asset-free checks of the MCC byte comparison."""

import io
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import mcc
import progress


class MccTest(unittest.TestCase):
    def test_relative_with_trailing_immediate(self):
        for kind in range(4, 10):
            with self.subTest(kind=kind):
                code = bytearray(b"xx" + struct.pack("<i", -7) + b"y" * (kind - 4))
                mcc.relocate(code, 2, kind, 0x180000100, 0x180000200, 0x180000000)
                self.assertEqual(struct.unpack_from("<i", code, 2)[0], -0x100 - len(code) - 7)
                self.assertEqual(code[6:], b"y" * (kind - 4))

    def test_image_relative_and_absolute(self):
        code = bytearray(12)
        mcc.relocate(code, 0, 1, 0x180001000, 0, 0x180000000)
        mcc.relocate(code, 8, 3, 0x180001000, 0, 0x180000000)
        self.assertEqual(struct.unpack("<QI", code), (0x180001000, 0x1000))
        with self.assertRaises(ValueError):
            mcc.relocate(code, 0, 20, 0, 0, 0)

    def test_compiled_call(self):
        # call callee, ret. The callee is below the caller. No game files or compiler needed.
        header = struct.pack("<2H3I2H", 0x8664, 1, 0, 76, 2, 0, 0)
        section = struct.pack("<8s6I2HI", b".text", 0, 0, 6, 60, 66, 0, 1, 0, 0x60001020)
        body = b"\xe8\0\0\0\0\xc3" + struct.pack("<IIH", 1, 1, 4)
        caller = struct.pack("<8sIhH2B", b"caller", 0, 1, 0x20, 2, 0)
        callee = struct.pack("<8sIhH2B", b"callee", 0, 0, 0, 2, 0)
        with tempfile.TemporaryDirectory() as work:
            obj = Path(work) / "call.obj"
            obj.write_bytes(header + section + body + caller + callee)
            addresses = {"caller": 0x180002000, "callee": 0x180001000}
            self.assertEqual(dict(mcc.linked_functions(obj, addresses, {"caller"}, 0x180000000)),
                             {"caller": b"\xe8\xfb\xef\xff\xff\xc3"})
            del addresses["callee"]
            with self.assertRaisesRegex(ValueError, "unmapped reference"):
                list(mcc.linked_functions(obj, addresses, {"caller"}, 0x180000000))

    def test_pooled_literal_must_match_even_with_correct_displacement(self):
        header = struct.pack("<2H3I2H", 0x8664, 2, 0, 122, 2, 0, 0)
        section = struct.Struct("<8s6I2HI")
        text = section.pack(b".text", 0, 0, 8, 100, 108, 0, 1, 0, 0x60001020)
        data = section.pack(b".rdata", 0, 0, 4, 118, 0, 0, 0, 0, 0x40001040)
        body = bytes.fromhex("48 8d 05 00 00 00 00 c3") + struct.pack("<IIH", 3, 1, 4) + b"abc\0"
        symbol = struct.Struct("<8sIhH2B")
        symbols = symbol.pack(b"load", 0, 1, 0x20, 2, 0) + symbol.pack(b"??_C@str", 0, 2, 0, 2, 0)

        class Image:
            base = 0x1000
            data = b"abc\0"

            @staticmethod
            def offset(rva):
                return 0 if rva == 16 else None

        with tempfile.TemporaryDirectory() as work:
            obj = Path(work) / "test.obj"
            obj.write_bytes(header + text + data + body + symbols)
            addresses = {"load": 0x1000, "??_C@str": 0x1010}
            image = Image()
            code = dict(mcc.linked_functions(obj, addresses, {"load"}, image.base, image=image))
            self.assertEqual(code["load"], bytes.fromhex("48 8d 05 09 00 00 00 c3"))
            image.data = b"xyz\0"
            with self.assertRaisesRegex(ValueError, "literal differs"):
                list(mcc.linked_functions(obj, addresses, {"load"}, image.base, image=image))

    def test_switch_table_with_reused_local_names(self):
        header = struct.pack("<2H3I2H", 0x8664, 1, 0, 102, 4, 0, 0)
        section = struct.pack("<8s6I2HI", b".text", 0, 0, 12, 60, 72, 0, 3, 0, 0x60001020)
        # The image-relative table contains two entries. Use two labels with the same spelling.
        body = bytes(12) + struct.pack("<IIH", 0, 1, 3) + struct.pack("<IIH", 4, 2, 3)
        body += struct.pack("<IIH", 8, 3, 4)  # REL32 to __ImageBase
        symbol = struct.Struct("<8sIhH2B")
        symbols = symbol.pack(b"switch", 0, 1, 0x20, 2, 0)
        symbols += b"".join(symbol.pack(b"$LN0", offset, 1, 0, 6, 0) for offset in (1, 5))
        symbols += symbol.pack(struct.pack("<II", 0, 4), 0, 0, 0, 2, 0)
        with tempfile.TemporaryDirectory() as work:
            obj = Path(work) / "switch.obj"
            obj.write_bytes(header + section + body + symbols + struct.pack("<I", 16) + b"__ImageBase\0")
            linked = dict(mcc.linked_functions(obj, {"switch": 0x180002000}, {"switch"}, 0x180000000))
            self.assertEqual(struct.unpack("<IIi", linked["switch"]), (0x2001, 0x2005, -0x200c))

    @patch("mcc_systems.system_sizes", return_value={10: 3, 40: 2})
    @patch("mcc_calls.call_sizes", return_value={50: 6})
    @patch("mcc_hs.script_sizes", return_value={})
    def test_inventory_counts_chained_code_and_mapped_leaves_once(self, scripts, calls, systems):
        functions = {10: [(10, 13)], 20: [(20, 24), (26, 28)], 30: [(30, 35)]}
        findings = [(10, 10, "C:/PRJH2A2/original/source/math.cpp", 1, ""),
                    (20, 20, r"c:\prjh2a2\original\source\math.cpp", 1, ""),
                    (30, 30, "c:/common/code/math.cpp", 1, "")]
        mapping = {"math": 10, "leaf": 40}, {"math.cpp": {"math": 3, "leaf": 2}}
        with patch("mcc_vtables.vtable_sizes", return_value={}), patch("mcc.Image"), patch("mcc.functions_of", return_value=functions), \
                patch("mcc.assertions_64", return_value=findings), patch("mcc.read_map", return_value=mapping):
            self.assertEqual(mcc.inventory(), (4, 17))
            self.assertEqual(calls.call_args.args[2], {10: 13, 40: 42})

    @patch("mcc_hs.script_sizes", return_value={200: 30, 300: 15})
    @patch("mcc_systems.system_sizes", return_value={300: 15, 400: 4})
    def test_virtual_methods_share_source_addresses(self, systems, scripts):
        with patch("mcc.source_sizes", return_value={100: 10}), patch("mcc_vtables.vtable_sizes") as tables:
            tables.return_value = {100: 10, 200: 30}
            self.assertEqual(mcc.discovered_sizes(None), {100: 10, 200: 30, 300: 15, 400: 4})
            tables.return_value = {100: 9}
            with self.assertRaisesRegex(ValueError, "Conflicting method size"):
                mcc.discovered_sizes(None)

    def test_header_only_and_mixed_source_evidence(self):
        functions = {i: [(i, i + 1)] for i in (10, 20, 30)}
        rows = [(i, i, "C:/PRJH2A2/Original/source/" + file, 4, "")
                for i, file in [(10, "a.h"), (20, "b.inl"), (30, "c.cpp")]]
        rows.append((30, 30, "C:/other/source/file.h", 1, ""))
        with patch("mcc.functions_of", return_value=functions), patch("mcc.assertions_64", return_value=rows):
            self.assertEqual(mcc.source_sizes(None), {10: 1, 20: 1})

    def test_partial_readme_preserves_other_programs(self):
        with tempfile.TemporaryDirectory() as work, patch("mcc.compare", return_value=(1, 1, 39)), \
                patch("mcc.inventory", return_value=(2000, 40000)), patch("sys.stdout", new_callable=io.StringIO):
            path = Path(work) / "README.md"
            legacy = "### Complete\n\nold"
            path.write_text(f"badge/Programs_matched-17%20of%2017-green\n{progress.START}\n{legacy}\n{progress.END}\nrest\n")
            progress.mcc_progress(path)
            updated = path.read_text()
            self.assertIn("Programs_matched-17%20of%2018-", updated)
            self.assertIn(f"{progress.START}\n{progress.OPEN_HEADER}\n| **mcc_release** |", updated)
            self.assertIn("`halo2_release.dll`, Jul 13 2023", updated)
            self.assertIn("**<0.1%** | 1 / 2,000 |", updated)
            self.assertTrue(updated.endswith(f"{legacy}\n{progress.END}\nrest\n"))
            progress.mcc_progress(path)
            self.assertEqual(path.read_text(), updated)
            progress.update_readme(path, legacy, "17%20of%2017")
            self.assertEqual(path.read_text(), updated)
            progress.update_readme(path, progress.OPEN_HEADER + "\n| **halo07** | ... |", "16%20of%2017")
            progress.mcc_progress(path)
            self.assertIn("Programs_matched-16%20of%2018-", path.read_text())
            self.assertEqual(path.read_text().count(progress.OPEN_HEADER), 1)
            self.assertEqual(path.read_text().count(progress.MCC_ROW), 1)
            self.assertIn("| **halo07** |", path.read_text())

    def test_aliases_do_not_add_code_or_hide_overlap(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "map.txt"
            rows = "100 9 x.cpp x\n100 - f y\n100 - f z\n110 - d pi\n110 - d literal\n"
            path.write_text(rows)
            addresses, units = mcc.read_map(path)
            self.assertEqual(units, {"x.cpp": {"x": 9}})
            self.assertEqual(addresses, dict(x=256, y=256, z=256, pi=272, literal=272))
            for invalid in ("100 9 y.cpp y", "100 - d y", "101 - f y", "105 1 x.cpp y"):
                path.write_text(rows.replace("100 - f y", invalid))
                with self.assertRaises(ValueError):
                    mcc.read_map(path)

    def test_bad_map(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "map.txt"
            for bad in ("180001001 2 x.cpp y", "180002000 2 x.cpp x", "180002000 0 x.cpp y"):
                path.write_text(f"180001000 2 x.cpp x\n{bad}\n")
                with self.assertRaises(ValueError):
                    mcc.read_map(path)


if __name__ == "__main__":
    unittest.main()
