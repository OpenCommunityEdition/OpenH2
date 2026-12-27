"""Asset-free checks of the data sizes emitted by the Xbox compiler."""

import struct
import tempfile
import unittest
from pathlib import Path

from check_data import strict_differences as differences
from codeview import data_sizes, type_size
from coff import Section, Symbol
from test_split import DATA, write_xbe
from test_verify_matches import compiled, word
from verify_matches import Addresses
from xbe import Xbe


def subsection(kind, data):
    return struct.pack("<II", kind, len(data)) + data + bytes(-len(data) % 4)


def symbol_record(kind, data):
    return struct.pack("<HH", len(data) + 2, kind) + data


def typed_object(raw, index, records=(), *, subsection_kind=0xF1):
    symbol = Symbol("_value", 0, 1, 0, 3)
    types = word(4) + b"".join(struct.pack("<HH", len(data) + 2, tag) + data for tag, data in records)
    record = symbol_record(0x110C, word(index) + bytes(6) + b"value\0")
    symbols = word(4) + subsection(subsection_kind, record)
    return compiled([symbol], [
        Section(".data", raw, [], len(raw), 0),
        Section(".debug$S", symbols, [(20, 0, 11), (24, 0, 10)], len(symbols), 0),
        Section(".debug$T", types, [], len(types), 0),
    ])


class DataSizeTest(unittest.TestCase):
    def compare(self, original, raw, index, *, exact=False, subsection_kind=0xF1):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "example.xbe"
            write_xbe(path, initialized=original)
            entries = {"_value": {"address": DATA, "size": len(original), "section": ".data", "exact_size": exact}}
            obj = typed_object(raw, index, subsection_kind=subsection_kind)
            return differences(obj, entries, Addresses([], {}), Xbe(path))

    def test_padding_is_outside_a_short(self):
        original = b"\xfd\xff\0\0h\0\1\0"
        self.assertEqual(self.compare(original, original[:2] + bytes(6), 0x11), ([], 1, {}, {}))
        self.assertEqual(self.compare(original, bytes(8), 0x11)[0][0][:3], ("_value", DATA, 0))

    def test_zeroes_in_the_declared_value_are_checked(self):
        for data, index in ((b"\x01", 0x30), (b"\xfd\xff", 0x11), (b"\0\0\0\x01", 0x12), (b"\0\1", 0)):
            with self.subTest(index=index):
                found, count, _, _ = self.compare(data, bytes(len(data)), index)
                self.assertEqual((len(found), count), (1, 1))

    def test_a_short_span_only_checks_the_prefix(self):
        for original, raw in ((bytes(4), bytes(8)), (bytes(8), bytes(4))):
            with self.subTest(length=len(original)):
                self.assertEqual(self.compare(original, raw, 0x41), ([], 1, {}, {"_value": (4, 8)}))

    def test_known_target_size_exceeds_the_compiler_declaration(self):
        for raw, index in ((bytes(8), 0x12), (bytes(4), 0)):
            with self.subTest(index=index):
                result = self.compare(word(0) + word(123), raw, index, exact=True)
                self.assertEqual(result, ([], 1, {}, {"_value": (4, 8)}))

    def test_secrel_addend_selects_the_declared_variable(self):
        obj = typed_object(bytes(8), 0x11)
        first = obj.coff.symbols[0]
        second = first._replace(name="_other", value=4)
        obj.coff.symbols.append(second)
        debug = obj.coff.sections[1]
        for anchor, offset, expected in ((first, 4, {second: 2}), (second, -4, {first: 2}),
                                         (first._replace(name=".data"), 4, {second: 2}), (first, 2, {})):
            with self.subTest(anchor=anchor, offset=offset):
                obj.coff.symbols = [first, second, anchor]
                data = debug.data[:20] + word(offset) + debug.data[24:]
                obj.coff.sections[1] = debug._replace(data=data, relocations=[(20, 2, 11)])
                self.assertEqual(data_sizes(obj.coff), expected)
        obj.coff.symbols = [first, second, first._replace(name=".data"), second._replace(name="alias")]
        obj.coff.sections[1] = debug._replace(data=debug.data[:20] + word(4) + debug.data[24:], relocations=[(20, 2, 11)])
        self.assertEqual(data_sizes(obj.coff), {})

    def test_objects_without_debug_information(self):
        symbol = Symbol("_value", 0, 1, 0, 3)
        self.assertEqual(data_sizes(compiled([symbol], [Section(".bss", b"", [], 8, 0)]).coff), {})

    def test_ignored_subsection_cannot_hide_a_data_difference(self):
        found, count, _, _ = self.compare(b"\x01\x02\0\0", b"\x01\0\0\0", 0x30, subsection_kind=0x800000F1)
        self.assertEqual((len(found), count), (1, 1))

    def test_secrel_for_a_record_nested_in_another_record_is_ignored(self):
        obj = typed_object(bytes(4), 0x30)
        debug = obj.coff.sections[1]
        nested = symbol_record(0x1234, debug.data[12:])
        data = word(4) + subsection(0xF1, nested)
        obj.coff.sections[1] = debug._replace(data=data, relocations=[(24, 0, 11)])
        self.assertEqual(data_sizes(obj.coff), {})

    def test_c13_subsections_respect_alignment_and_empty_symbol_blocks(self):
        obj = typed_object(bytes(4), 0x11)
        debug = obj.coff.sections[1]
        prefix = subsection(0xF1, b"") + subsection(0xF3, b"\0")
        data = debug.data[:4] + prefix + debug.data[4:]
        relocations = [(offset + len(prefix), index, kind) for offset, index, kind in debug.relocations]
        obj.coff.sections[1] = debug._replace(data=data, relocations=relocations)
        self.assertEqual(data_sizes(obj.coff), {obj.coff.symbols[0]: 2})

    def test_record_cannot_cross_a_subsection_boundary(self):
        obj = typed_object(bytes(4), 0x11)
        debug = obj.coff.sections[1]
        data = debug.data[:8] + word(16) + debug.data[12:28] + subsection(0xF3, b"\0")
        obj.coff.sections[1] = debug._replace(data=data)
        with self.assertRaisesRegex(ValueError, "CodeView symbol record"):
            data_sizes(obj.coff)

    def test_zero_length_c13_symbol_subsection_does_not_claim_an_unframed_tail(self):
        obj = typed_object(bytes(4), 0x11)
        debug = obj.coff.sections[1]
        data = debug.data[:8] + word(0) + debug.data[12:]
        obj.coff.sections[1] = debug._replace(data=data)
        with self.assertRaisesRegex(ValueError, "CodeView subsection length"):
            data_sizes(obj.coff)

    def test_vc71_terminal_symbols_use_the_rest_of_the_section(self):
        obj = typed_object(bytes(4), 0x11)
        debug = obj.coff.sections[1]
        version = (13, 10, 3077)
        compiler = symbol_record(0x1101, word(0) + b"example.obj\0") + symbol_record(
            0x1116, struct.pack("<I7H", 1, 6, *version, *version) + b"VC7.1\0")
        terminal_header = struct.pack("<II", 0xF1, 0)
        for header in (terminal_header + compiler, subsection(0xF1, compiler) + terminal_header):
            with self.subTest(terminal=len(header) == len(terminal_header + compiler)):
                data = debug.data[:4] + header + debug.data[12:]
                shift = len(header) - len(terminal_header)
                relocations = [(offset + shift, index, kind) for offset, index, kind in debug.relocations]
                obj.coff.sections[1] = debug._replace(data=data, relocations=relocations)
                self.assertEqual(data_sizes(obj.coff), {obj.coff.symbols[0]: 2})

    def test_typed_declarations(self):
        records = [
            (0x1001, word(0x21) + bytes(2)),  # const unsigned short
            (0x1507, bytes(4) + word(0x1000)),  # enum
            (0x1002, word(0x1001) + word(0x40A)),  # pointer
            (0x1503, word(0x1002) + word(0x22) + b"L\0"),  # 19 pointers
            (0x1505, bytes(16) + struct.pack("<HH", 0x8002, 0x8123)),
            (0x1504, bytes(16) + struct.pack("<HI", 0x8004, 0x10008)),
            (0x1506, bytes(8) + b"\x10\0"),
        ]
        for i, size in enumerate((2, 2, 4, 76, 0x8123, 0x10008, 16)):
            obj = typed_object(b"", 0x1000 + i, records)
            self.assertEqual(data_sizes(obj.coff), {obj.coff.symbols[0]: size})
        self.assertEqual(type_size(0x470, []), 4)
        self.assertIsNone(type_size(0x1000, [(0x1505, bytes(18))]))
        self.assertIsNone(type_size(0x1000, [(0x1002, word(0x11) + word(0x6A))]))

    def test_invalid_type_index_or_record(self):
        for records in ([], [(0x1001, word(0x1000))]):
            with self.assertRaisesRegex(ValueError, "Invalid CodeView"):
                data_sizes(typed_object(b"", 0x1000, records).coff)
        obj = typed_object(b"", 0x11)
        obj.coff.sections[2] = obj.coff.sections[2]._replace(data=word(4) + word(20))
        with self.assertRaisesRegex(ValueError, "type length"):
            data_sizes(obj.coff)


if __name__ == "__main__":
    unittest.main()
