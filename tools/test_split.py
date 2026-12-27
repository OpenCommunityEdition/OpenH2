#!/usr/bin/env python3
"""Asset-free regression tests for supplemental function boundaries."""

import re
import struct
import sys
import tempfile
import unittest
from contextlib import chdir
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bootstrap
from coff import Section, Symbol as CoffSymbol
from linker_map import LinkerMap, Symbol
from split import (Splitter, apply_symbol_corrections, data_size, load_data_symbols, load_data_words, load_extra_symbols,
                   load_first_indices, load_outside, unwind_labels)
from verify_matches import Addresses
from verify_split import DIR32, REL32, SplitReferences, check_functions, check_sections
from xbe import EXECUTABLE, WRITABLE, Xbe


PE_BASE = 0x20000
TEXT = PE_BASE + 0x1000
RDATA = PE_BASE + 0x2000
DATA = PE_BASE + 0x3000
TIMESTAMP = 0x12345678
LIBRARIES = {"game", "executable"}

FIRST = b"\x31\xc0\xc3"  # xor eax, eax; ret
LOCAL = b"\xb8" + struct.pack("<I", TEXT + 0x10) + b"\xc3"  # mov eax, restored_public; ret
PUBLIC = b"\x40\xc3"  # inc eax; ret
LAST = b"\xc3"  # ret
TEXT_BYTES = b"".join(code.ljust(8, b"\xcc") for code in (FIRST, LOCAL, PUBLIC, LAST))

THUNK = TEXT + 8
CLEANUP = TEXT + 0x14
UNWIND_MAP = RDATA + 0x20


def write_xbe(path, text_virtual_size=None, *, text=TEXT_BYTES, rdata=b"\0" * 4, initialized=b"\0" * 4,
              data_virtual_size=None):
    base = 0x10000
    headers = 0x180
    names = 0x240
    image = bytearray(0x260)
    image[:4] = b"XBEH"
    struct.pack_into("<I", image, 0x104, base)
    struct.pack_into("<2I", image, 0x11C, 3, base + headers)
    struct.pack_into("<I", image, 0x13C, PE_BASE)
    struct.pack_into("<I", image, 0x148, TIMESTAMP)
    for index, (name, flags, address, virtual_size, data) in enumerate((
        (b".text\0", EXECUTABLE, TEXT, text_virtual_size or len(text), text),
        (b".rdata\0", 0, RDATA, len(rdata), rdata),
        (b".data\0", WRITABLE, DATA, data_virtual_size or len(initialized), initialized),
    )):
        struct.pack_into("<6I", image, headers + index * 56, flags, address, virtual_size,
                         len(image), len(data), base + names)
        image[names:names + len(name)] = name
        names += len(name)
        image.extend(data)
    path.write_bytes(image)


class SplitReferenceTest(unittest.TestCase):
    def setUp(self):
        path = Path(self.enterContext(tempfile.TemporaryDirectory())) / "test.xbe"
        write_xbe(path, rdata=b"same" * 3 + b"diff")
        self.xbe = Xbe(path)
        self.model = {
            "functions": [{"name": "callee", "start": TEXT + 8, "public": False},
                          {"name": "library", "start": TEXT + 16, "public": True}],
            "names": [{"name": "table", "addr": RDATA, "public": False, "public_aliases": ["alias"]}],
            "segments": [{"class": name, "start": addr} for name, addr in
                         (("DATA", DATA), ("CONST", RDATA), ("BSS", DATA + 4))],
            "relocations": [{"addr": TEXT + 1, "target": RDATA + 2, "type": "OFF32", "size": 4}],
        }
        self.external = CoffSymbol("callee", 0, 0, 0x20, 2)

    def test_external_call_needs_an_export(self):
        symbols = {"callee": {"address": TEXT + 8, "scope": "static"}}
        references = SplitReferences(self.model, {"other.obj": symbols})
        self.assertFalse(references.matches(self.xbe, symbols, self.external, REL32, TEXT + 1, 0, 3))
        self.assertFalse(references.matches(self.xbe, {}, self.external, REL32, TEXT + 1, 0, 3))
        library = self.external._replace(name="library")
        self.assertTrue(references.matches(self.xbe, {}, library, REL32, TEXT + 1, 0, 11))
        symbols["callee"]["scope"] = "global"
        references = SplitReferences(self.model, {"other.obj": symbols})
        self.assertTrue(references.matches(self.xbe, {}, self.external, REL32, TEXT + 1, 0, 3))

    def test_image_reference_needs_the_exact_site_name_and_addend(self):
        references = SplitReferences(self.model, {})
        table = self.external._replace(name="table", type=0)
        alias = table._replace(name="alias")
        self.assertTrue(references.matches(self.xbe, {}, alias, DIR32, TEXT + 2, 2, RDATA + 2))
        self.assertFalse(references.matches(self.xbe, {}, table, DIR32, TEXT + 2, 2, RDATA + 2))
        self.assertFalse(references.matches(self.xbe, {}, table, DIR32, TEXT + 1, 1, RDATA + 2))
        self.assertFalse(references.matches(self.xbe, {}, table, DIR32, TEXT + 1, 1, RDATA + 1))
        self.assertFalse(references.matches(self.xbe, {}, self.external, DIR32, TEXT + 1, 2, RDATA + 2))
        self.assertTrue(references.matches(self.xbe, {}, table, DIR32, TEXT + 1, 2, RDATA + 2))
        self.assertEqual(references.image_references, 1)

    def test_duplicate_constant_must_be_identical_and_unassigned(self):
        local = {"table": {"scope": "static", "address": RDATA, "section": ".rdata", "size": 4}}
        target = CoffSymbol("table", 0, 2, 0, 3)
        self.model["relocations"] = []
        for i, other in enumerate((RDATA + 4, RDATA + 8, RDATA + 12)):
            self.model["names"].append({"name": "table", "addr": other, "public": False})
            self.model["relocations"].append({"addr": TEXT + 4 * i, "target": other, "type": "OFF32", "size": 4})
        units = {"here.obj": local, "other.obj": {"table": {"address": RDATA + 8, "scope": "static"}}}
        references = SplitReferences(self.model, units)
        self.assertTrue(references.matches(self.xbe, local, target, DIR32, TEXT, 0, RDATA))
        self.assertTrue(references.matches(self.xbe, local, target, DIR32, TEXT, 0, RDATA + 4))
        self.assertFalse(references.matches(self.xbe, local, target, DIR32, TEXT + 4, 0, RDATA + 8))
        self.assertFalse(references.matches(self.xbe, local, target, DIR32, TEXT + 8, 0, RDATA + 12))
        self.assertEqual(references.image_references, 1)


class SupplementalFunctionsTest(unittest.TestCase):
    def setUp(self):
        directory = self.enterContext(tempfile.TemporaryDirectory())
        self.root = Path(directory)
        self.enterContext(chdir(self.root))  # keep the instruction cache with the synthetic images
        self.xbe_path = self.root / "test.xbe"
        self.symbols_path = self.root / "symbols.txt"
        write_xbe(self.xbe_path)
        self.xbe = Xbe(self.xbe_path)

    def linker_map(self, base=PE_BASE, text_size=len(TEXT_BYTES), extra_contributions=""):
        path = self.root / "test.map"
        text_address = base + (TEXT - PE_BASE)
        path.write_text(
            f" Timestamp is {TIMESTAMP:08x}\n"
            f" Preferred load address is {base:08x}\n"
            f" 0001:00000000 {text_size:08x}H .text CODE\n"
            f"{extra_contributions}"
            f" 0001:00000000       first {text_address:08x} f game:known.obj\n"
            f" 0001:00000018       last {text_address + 0x18:08x} f game:known.obj\n",
            encoding="ascii",
        )
        return LinkerMap(path)

    def split(self, contents, linker_map=None, reconstructed=True):
        if linker_map is None:
            linker_map = self.linker_map()
        self.symbols_path.write_text(contents, encoding="ascii")
        apply_symbol_corrections(self.symbols_path, self.xbe, linker_map, LIBRARIES)
        raw, pointers = load_data_words(self.symbols_path, self.xbe)
        extra, exported, exact = load_data_symbols(self.symbols_path)
        return Splitter(self.xbe, linker_map, extra, LIBRARIES, exported=exported, exact_sizes=exact,
                        raw=raw, pointers=pointers, outside=load_outside(self.symbols_path),
                        reconstructed_map=reconstructed)

    def assert_invalid_symbols(self, contents, line, message, linker_map=None):
        location = re.escape(f"{self.symbols_path}:{line}: ")
        with self.assertRaisesRegex(SystemExit, location + ".*" + re.escape(message)):
            self.split(contents, linker_map)

    def test_supplemental_functions_own_their_code_and_keep_scope(self):
        without_supplement = self.split("")
        self.assertEqual(without_supplement.functions, {TEXT: 0x12, TEXT + 0x18: 1})
        self.assertEqual(without_supplement.relocations(jobs=1), {})

        splitter = self.split(
            f"function {TEXT + 0x10:#x} executable/public.obj global restored_public\n"
            f"function {TEXT + 8:#x} game/local.obj static restored_local # between map symbols\n"
        )
        units, skipped = splitter.units()
        self.assertEqual(skipped, 0)
        self.assertEqual(units, {
            "game/known.obj": {
                "first": {"address": TEXT, "size": len(FIRST), "scope": "global"},
                "last": {"address": TEXT + 0x18, "size": len(LAST), "scope": "global"},
            },
            "game/local.obj": {
                "restored_local": {"address": TEXT + 8, "size": len(LOCAL), "scope": "static"},
            },
            "executable/public.obj": {
                "restored_public": {"address": TEXT + 0x10, "size": len(PUBLIC), "scope": "global"},
            },
        })
        code = {name: self.xbe.read(entry["address"], entry["size"])
                for entries in units.values() for name, entry in entries.items()}
        self.assertEqual(code, {"first": FIRST, "restored_local": LOCAL, "restored_public": PUBLIC, "last": LAST})

        relocs = splitter.relocations(jobs=1)
        self.assertEqual(relocs, {TEXT + 9: TEXT + 0x10})
        model = splitter.model(relocs)
        self.assertEqual(model["meta"]["input_file"], self.xbe_path.name)
        functions = [(f["name"], f["start"], f["end"], f["static"], f["public"])
                     for f in model["functions"]]
        self.assertEqual(functions, [
            ("first", TEXT, TEXT + len(FIRST), False, True),
            ("restored_local", TEXT + 8, TEXT + 8 + len(LOCAL), True, False),
            ("restored_public", TEXT + 0x10, TEXT + 0x10 + len(PUBLIC), False, True),
            ("last", TEXT + 0x18, TEXT + 0x18 + len(LAST), False, True),
        ])

    def test_object_must_define_every_expected_function_once(self):
        entries = {"first": {"address": TEXT, "size": len(FIRST)}, "n": {"section": ".bss"}}
        first = CoffSymbol("first", 0, 1, 0x20, 2)
        unrelated = [None, CoffSymbol("external", 0, 0, 0x20, 2), CoffSymbol("n", 0, 2, 0, 3)]
        check_functions("known.obj", entries, [first, *unrelated])
        for functions in ([], [first, first], [first, first._replace(name="unexpected")]):
            with self.subTest(functions=functions), self.assertRaisesRegex(SystemExit, "known.obj: .*definition"):
                check_functions("known.obj", entries, [*functions, *unrelated])

    def test_bss_requires_a_definition_within_the_section(self):
        entries = {"counter": {"section": ".bss", "size": 4, "scope": "static"}}
        obj = SimpleNamespace(symbols=[CoffSymbol("counter", 8, 1, 0, 3)],
                              sections=[Section(".bss", b"", [], 12, 0)])
        check_sections("known.obj", entries, obj)
        for section in (Section(".bss", b"", [], 11, 0), Section(".data", bytes(12), [], 12, 0)):
            obj.sections = [section]
            with self.assertRaisesRegex(SystemExit, "does not fit"):
                check_sections("known.obj", entries, obj)
        obj.symbols = [CoffSymbol("counter", 0, 0, 0, 2)]
        with self.assertRaisesRegex(SystemExit, "no definition"):
            check_sections("known.obj", entries, obj)

    def test_verify_linkage_and_duplicate_definitions(self):
        entries = {"counter": {"section": ".data", "size": 4, "scope": "global"}}
        symbol = CoffSymbol("counter", 0, 1, 0, 2)
        obj = SimpleNamespace(symbols=[symbol], sections=[Section(".data", bytes(4), [], 4, 0)])
        check_sections("known.obj", entries, obj)
        obj.symbols = [symbol, symbol]
        with self.assertRaisesRegex(SystemExit, "duplicate definition"):
            check_sections("known.obj", entries, obj)
        obj.symbols = [symbol._replace(storage=3)]
        with self.assertRaisesRegex(SystemExit, "expected global linkage"):
            check_sections("known.obj", entries, obj)

    def test_relocations_have_to_fit_inside_a_definition(self):
        entries = {"first": {"size": 5, "scope": "global"}, "second": {"size": 6, "scope": "static"}}
        symbols = [CoffSymbol("first", 0, 1, 0x20, 2), CoffSymbol("second", 8, 1, 0x20, 3), None]
        section = Section(".text", bytes(16), [(1, 1, 20), (9, 0, 6)], 16, 0)
        obj = SimpleNamespace(symbols=symbols, sections=[section])
        check_sections("known.obj", entries, obj)
        for field in ((4, 0, 20), (5, 0, 6), (10, 1, 6), (12, 0, 6), (0, 2, 6), (1, 1, 0)):
            obj.sections = [section._replace(relocations=[(9, 0, 6), field])]
            with self.subTest(field=field), self.assertRaisesRegex(SystemExit, "invalid relocation"):
                check_sections("known.obj", entries, obj)
        for changed in (section._replace(name=".bss"), section._replace(size=13)):
            obj.sections = [changed]
            with self.assertRaisesRegex(SystemExit, "does not fit"):
                check_sections("known.obj", entries, obj)

    def test_addresses_are_xbe_virtual_addresses_when_map_is_relocated(self):
        map_base = PE_BASE + 0x800
        linker_map = self.linker_map(base=map_base)
        entry = f"function {TEXT + 8:#x} game/local.obj static restored_local\n"
        units, _ = self.split(entry, linker_map).units()
        self.assertEqual(units["game/known.obj"]["first"]["size"], len(FIRST))
        self.assertEqual(units["game/local.obj"]["restored_local"]["address"], TEXT + 8)
        self.assertEqual(linker_map.symbols[-1].address, TEXT + 8 + map_base - PE_BASE)

        map_address = TEXT + 8 + map_base - PE_BASE
        self.assert_invalid_symbols(
            f"function {map_address:#x} game/local.obj static restored_local\n",
            1, "outside .text", self.linker_map(base=map_base),
        )
        self.assert_invalid_symbols(
            f"function {TEXT:#x} game/known.obj global duplicate\n",
            1, "already has a symbol", self.linker_map(base=map_base),
        )

    def test_duplicate_address_in_supplement(self):
        self.assert_invalid_symbols(
            f"function {TEXT + 8:#x} game/local.obj static restored_local\n"
            f"function {TEXT + 8:#x} executable/public.obj global dupe\n",
            2, "already has a symbol",
        )
        self.assert_invalid_symbols(f"function {TEXT + 8:#x} game/known.obj global first", 1, "already defines")

    def test_correct_inline_owner_retains_the_function_and_its_references(self):
        linker_map = self.linker_map()
        # An inline body from a header was attributed to a different contributor.
        original = replace(linker_map.symbols[0], address=TEXT + 16, offset=16, name="referenced",
                           inline=True, object="other.obj")
        linker_map.symbols.append(original)
        contents = f"inline {TEXT + 16:#x} game/other.obj known.obj referenced"
        splitter = self.split(contents, linker_map)
        self.assertEqual(linker_map.symbols[-1], replace(original, object="known.obj"))
        units, skipped = splitter.units()
        self.assertEqual(skipped, 0)
        self.assertEqual(list(units), ["game/known.obj"])
        self.assertEqual(set(units["game/known.obj"]), {"first", "last", "referenced"})
        self.assertEqual(splitter.names[TEXT + 16], "referenced")
        self.assertEqual(splitter.relocations(1), {TEXT + 9: TEXT + 16})

    def test_shared_address_preserves_linkage_of_each_name(self):
        linker_map = self.linker_map()
        local = replace(linker_map.symbols[0], name="private_name", static=True, offset=8, address=TEXT + 8)
        public = replace(local, library="sdk", object="external.obj", name="public_name", static=False)
        linker_map.symbols.extend([local, public, replace(public, name="alias")])
        splitter = self.split("", linker_map)
        model = splitter.model({})
        function = next(f for f in model["functions"] if f["start"] == TEXT + 8)
        self.assertEqual((function["name"], function["static"], function["public"]), ("private_name", True, False))
        units, _ = splitter.units()
        addresses = Addresses(model["names"], units)
        for name, expected in (("private_name", None), ("public_name", TEXT + 8), ("alias", TEXT + 8)):
            symbol = CoffSymbol(name, 0, 0, 0x20, 2)
            self.assertEqual(addresses.resolve(name, units["game/known.obj"], symbol), expected)

    def test_pooled_literal_move_preserves_address_size_and_linkage(self):
        linker_map = self.linker_map()
        literal = Symbol(2, 0, "??_C@literal", RDATA, False, False, False, "game", "other.obj")
        linker_map.symbols.append(literal)
        directive = f"pooled {RDATA:#x} game/other.obj known.obj {literal.name}"
        self.assert_invalid_symbols(directive.replace("known.obj", "missing.obj"), 1, "unknown destination", linker_map)
        self.assert_invalid_symbols(directive.replace("literal", "different"), 1, "expected one pooled", linker_map)
        self.assert_invalid_symbols(directive.replace("??_C@", ""), 1, "string literal", linker_map)
        self.assert_invalid_symbols(directive.replace(hex(RDATA), hex(DATA)), 1, "string literal", linker_map)
        splitter = self.split(directive, linker_map)
        units, skipped = splitter.units()
        self.assertEqual((list(units), skipped), (["game/known.obj"], 0))
        self.assertEqual(units["game/known.obj"][literal.name],
                         {"address": RDATA, "size": 1, "scope": "global", "section": ".rdata"})
        self.assertEqual(linker_map.symbols[-1], replace(literal, object="known.obj"))

    def test_encoded_string_size_includes_embedded_nuls(self):
        for name, raw in (("??_C@_03TEST@a@", b"a\0b\0"), ("??_C@_17TEST@a@", "a\0b\0".encode("utf-16le")),
                          ("??_C@_0BC@TEST@a@", b"a\0" + b"b" * 15 + b"\0")):
            with self.subTest(name=name):
                self.assertEqual(data_size(name, raw + b"next"), len(raw))
                self.assertEqual(data_size(name, raw[:-1]), len(raw) - 1)

    def test_supplemental_literal_definitions_have_external_linkage(self):
        for name in ("??_C@_03TEST@a@", "__real@00000000"):
            split = self.split(f"{name} = {RDATA:#x} known.obj size:0x4")
            self.assertEqual(split.units()[0]["game/known.obj"][name]["scope"], "global")
            names = split.model({})["names"]
            self.assertTrue(next(row for row in names if row["name"] == name)["public"])
            self.assertFalse(self.split(f"{name} = {RDATA:#x} known.obj").exported)

    def test_shared_global_must_already_be_public_at_that_address(self):
        linker_map = self.linker_map()
        linker_map.symbols.append(Symbol(2, 0, "table", RDATA, False, False, False, "game", "other.obj"))
        entry = f"table = {RDATA:#x} known.obj size:0x4 global"
        local = self.split(entry, linker_map).units()[0]
        self.assertEqual(local["game/known.obj"]["table"], local["game/other.obj"]["table"])
        with self.assertRaisesRegex(SystemExit, "cannot override map linkage"):
            self.split(entry.replace("table", "other"), linker_map)

    def test_inline_destination_in_another_library(self):
        linker_map = self.linker_map()
        first = linker_map.symbols[0]
        linker_map.symbols.append(replace(first, name="helper", inline=True, offset=16, address=TEXT + 16))
        linker_map.symbols.append(replace(first, name="caller", library="", offset=8, address=TEXT + 8))
        entry = f"inline {TEXT + 16:#x} game/known.obj executable/known.obj helper"
        self.assert_invalid_symbols(entry.replace("executable/", "other/"), 1, "unknown destination", linker_map)
        splitter = self.split(entry, linker_map)
        units, skipped = splitter.units()
        self.assertEqual(skipped, 0)
        self.assertEqual(set(units["game/known.obj"]), {"first", "last"})
        self.assertEqual(set(units["executable/known.obj"]), {"caller", "helper"})
        self.assertEqual(units["executable/known.obj"]["helper"]["size"], len(PUBLIC))
        self.assertEqual(splitter.relocations(1), {TEXT + 9: TEXT + 16})

    def test_wrong_inline_claim_is_rejected(self):
        contents = f"inline {TEXT:#x} game/other.obj known.obj first"
        for change, message in (
            ({"inline": False}, "expected one inline"),
            ({"name": "not_first"}, "expected one inline"),
            ({"object": "another.obj"}, "expected one inline"),
            ({"function": False}, "expected one inline"),
            ({"address": TEXT + 8}, "expected one inline"),
        ):
            with self.subTest(change=change):
                linker_map = self.linker_map()
                inline = replace(linker_map.symbols[0], inline=True, object="other.obj")
                linker_map.symbols[0] = replace(inline, **change)
                self.assert_invalid_symbols(contents, 1, message, linker_map)
        self.assert_invalid_symbols(contents.replace("known.obj", "missing.obj"), 1, "unknown destination")

    def test_final_short_branch_displacement_can_look_like_padding(self):
        for opcode in (b"\xeb", b"\x75"):  # jmp, jne
            with self.subTest(opcode=opcode):
                code = b"\x90" * 50 + opcode + b"\xcc"  # back to the first nop
                write_xbe(self.xbe_path, text=TEXT_BYTES[:24] + code + b"\xcc" * 4)
                self.xbe = Xbe(self.xbe_path)
                split = self.split("", self.linker_map(text_size=self.xbe.section(".text").raw_size))
                self.assertEqual(split.functions[TEXT + 24], len(code))

    def test_padding_after_an_immediate_ending_in_a_jump_opcode(self):
        code = b"\x90" * 46 + b"\xb8\x00\x00\x00\xeb"  # mov eax, 0xeb000000
        write_xbe(self.xbe_path, text=TEXT_BYTES[:24] + code + b"\xcc" * 4)
        self.xbe = Xbe(self.xbe_path)
        split = self.split("", self.linker_map(text_size=self.xbe.section(".text").raw_size))
        self.assertEqual(split.functions[TEXT + 24], len(code))

    def aligned_fixture(self, first=FIRST, second=PUBLIC, *, base=PE_BASE, next_owner="known.obj", caller=None,
                        callee=TEXT, local_call=True):
        def call(at, target):
            return b"\xe8" + struct.pack("<i", target - (at + 5)) + b"\xc3"

        if caller is None:
            caller = call(TEXT + 64, TEXT + 16)
        last = call(TEXT + 48, TEXT + 32) if local_call else LAST
        text = b"".join(part.ljust(16, b"\xcc") for part in
                        (first, second, call(TEXT + 32, callee), last, caller))
        write_xbe(self.xbe_path, text=text)
        self.xbe = Xbe(self.xbe_path)
        linker_map = self.linker_map(base=base, text_size=len(text))
        begin, end = linker_map.symbols
        linker_map.symbols[1] = replace(end, offset=48, address=begin.address + 48, object=next_owner)
        linker_map.symbols.append(replace(end, offset=64, address=begin.address + 64, name="caller", object="other.obj"))
        return linker_map

    def test_reconstructed_map_keeps_every_aligned_body(self):
        for base in (PE_BASE, PE_BASE + 0x800):
            with self.subTest(base=base):
                linker_map = self.aligned_fixture(base=base)
                original = linker_map.symbols.copy()
                sp = self.split("", linker_map)
                self.assertEqual(linker_map.symbols, original)
                units, skipped = sp.units()
                self.assertEqual(skipped, 0)
                local = units["game/known.obj"]
                self.assertEqual(local["first"]["size"], len(FIRST))
                self.assertEqual(local["last"]["size"], 6)
                self.assertEqual(local[f"sub_{TEXT + 16:X}"], {"address": TEXT + 16, "size": 2, "scope": "global"})
                self.assertEqual(local[f"sub_{TEXT + 32:X}"], {"address": TEXT + 32, "size": 6, "scope": "static"})
                model = sp.model({})
                rows = {s["start"]: (s["end"], s["public"]) for s in model["functions"]}
                self.assertEqual(rows[TEXT + 16], (TEXT + 18, True))
                self.assertEqual(rows[TEXT + 32], (TEXT + 38, False))
                self.assertEqual(sum(e["size"] for e in local.values()), 17)
                # A map with a private symbol does not invoke the older public-only map scanner.
                linker_map.symbols[1] = replace(linker_map.symbols[1], static=True)
                self.assertEqual(self.split("", linker_map, reconstructed=False).functions[TEXT], 38)

    def test_reject_ambiguous_interior_alignment(self):
        # A return in a mov immediate, an interior branch, or a call after a
        # return does not establish an independent function.
        for args in ({"first": b"\xb8\x00\x00\x00\xc3"},
                     {"first": b"\x75\x0e\xc3"},
                     {"first": b"\xff\xe1\xc3"},
                     {"first": b"\xf2\xeb\x0e\xc3"},  # bnd jmp into the next body
                     {"first": b"\x0f\x0b\xc3"},  # ud2
                     {"second": b"\x90\x90"},
                     {"next_owner": "other.obj"},
                     {"callee": DATA},
                     {"local_call": False},
                     {"caller": b"\xc3"},
                     {"caller": b"\xf2\xeb\x05\xe8" + struct.pack("<i", -56) + b"\xc3"},
                     {"caller": b"\x0f\x0b\xe8" + struct.pack("<i", -55) + b"\xc3"},
                     {"caller": b"\xc3\xe8" + struct.pack("<i", -54) + b"\xc3"},
                     {"caller": b"\xb8\xe8" + struct.pack("<i", -54) + b"\xc3"}):
            with self.subTest(args=args):
                sp = self.split("", self.aligned_fixture(**args))
                self.assertEqual(sp.functions[TEXT], 38)
                self.assertNotIn(TEXT + 16, sp.functions)
                self.assertNotIn(TEXT + 32, sp.functions)

    def test_decoded_return_and_padding_determine_the_boundary(self):
        first = b"\xb8\x11\xc3\xcc\x22\xc3"  # mov eax, 22CCC311h; ret
        second = b"\x31\xc0\xc2\x04\x00"  # xor eax, eax; ret 4
        for a, b in ((first, PUBLIC), (FIRST, second), (first, second)):
            with self.subTest(first=a, second=b):
                sp = self.split("", self.aligned_fixture(first=a, second=b))
                self.assertEqual(sp.functions[TEXT], len(a))
                self.assertEqual(sp.functions[TEXT + 16], len(b))
                self.assertEqual(sp.functions[TEXT + 32], 6)

    def test_call_after_a_branch_affects_linkage_but_cannot_establish_a_boundary(self):
        # The first call identifies the first missing entry. The second reaches
        # a different entry already confirmed by a call in the same object.
        caller = (b"\xe8" + struct.pack("<i", -53) + b"\x85\xc0\x74\x05\xe8" +
                  struct.pack("<i", -46) + b"\xc3")
        sp = self.split("", self.aligned_fixture(caller=caller))
        self.assertEqual(sp.units()[0]["game/known.obj"][f"sub_{TEXT + 32:X}"]["scope"], "global")
        sp = self.split("", self.aligned_fixture(caller=caller, local_call=False))
        self.assertEqual(sp.functions[TEXT], 38)
        self.assertNotIn(TEXT + 32, sp.functions)

    def test_explicit_labels_take_priority_over_inferred_starts(self):
        linker_map = self.aligned_fixture()
        sp = self.split(f"function {TEXT + 16:#x} game/known.obj global known_second", linker_map)
        self.assertEqual(sp.names[TEXT + 16], "known_second")
        self.assertEqual(sp.functions[TEXT], len(FIRST))
        self.assertEqual(sp.functions[TEXT + 16], len(PUBLIC))
        self.assertEqual(sp.functions[TEXT + 32], 6)

    def test_duplicate_supplemental_data(self):
        self.assert_invalid_symbols("a = 0x22000 local.obj\nb = 0x22000 local.obj\n", 2, "already has")
        self.assertEqual(len(self.split("a = 0x22000 one.obj\na = 0x22004 two.obj\n").extra), 2)

    def test_global_supplemental_data_retains_its_linkage_and_extent(self):
        entry = f"_settings = {DATA:#x} known.obj size:0x4"
        for suffix, scope in (("", "static"), (" raw global", "global"), (" from:0x8 global", "global")):
            split = self.split(entry + suffix)
            settings = split.units()[0]["game/known.obj"]["_settings"]
            self.assertEqual(settings["scope"], scope)
            self.assertEqual(settings["size"], 4)
            definition = next(row for row in split.model({})["names"] if row["addr"] == DATA)
            self.assertEqual(definition["public"], scope == "global")
            self.assertEqual(split.raw, [(DATA, DATA + 4)] if "raw" in suffix else [])
            self.assertEqual(load_first_indices(self.symbols_path), {DATA: 8} if "from" in suffix else {})
        self.assert_invalid_symbols(entry.replace("size:0x4", "global"), 1, "expected")
        self.assert_invalid_symbols(entry.replace("size:0x4", "size:0x0"), 1, "positive size")
        linker_map = self.linker_map()
        linker_map.symbols.append(Symbol(3, 0, "_settings", DATA, False, False, True, "game", "known.obj"))
        with self.assertRaisesRegex(SystemExit, "cannot override map linkage"):
            self.split(entry + " global", linker_map)

    def test_verified_size_is_distinct_from_a_gap_with_alignment(self):
        entry = f"_words = {DATA:#x} known.obj size:0x4"
        for suffix in ("", " raw", " global", " exact", " raw global exact"):
            split = self.split(entry + suffix)
            words = split.units()[0]["game/known.obj"]["_words"]
            self.assertEqual(words.get("exact_size", False), "exact" in suffix)
            self.assertEqual(load_extra_symbols(self.symbols_path)[DATA], ("_words", "known.obj", 4))
        self.assert_invalid_symbols(entry.replace("size:0x4", "exact"), 1, "expected")

    def test_external_global_requires_an_sdk_owner_in_the_same_section(self):
        external = DATA + 0x1000
        self.xbe.sections.append(replace(self.xbe.section(".data"), name="SDK", va=external, vsize=8))
        linker_map = self.linker_map()
        linker_map.symbols.append(Symbol(4, 4, "callback", external + 4, False, False, False, "sdk", "globals.obj"))
        entry = f"_counter = {external:#x} sdk/globals.obj size:0x4 global"
        split = self.split(entry, linker_map)
        units, _ = split.units()
        self.assertEqual(list(units), ["game/known.obj"])
        self.assertNotIn("_counter", units["game/known.obj"])
        name = next(row for row in split.model({})["names"] if row["addr"] == external)
        self.assertEqual(name["name"], "_counter")
        self.assertTrue(name["public"])
        self.assertFalse(name["is_func"])
        for bad in (entry.replace("sdk/", "unknown/"), entry.replace("sdk/", ""),
                    entry.replace(hex(external), hex(DATA)), entry.replace("size:0x4", "size:0xC")):
            with self.subTest(bad=bad), self.assertRaisesRegex(SystemExit, "no object named"):
                self.split(bad, linker_map).units()

    def test_reconstructed_data_ranges_stop_at_supplemental_starts(self):
        write_xbe(self.xbe_path, initialized=bytes(12), data_virtual_size=24)
        self.xbe = Xbe(self.xbe_path)
        linker_map = self.linker_map()
        for offset in (0, 12):
            linker_map.symbols.append(Symbol(3, offset, f"data{offset}", DATA + offset, False, False,
                                             False, "game", "known.obj"))
        supplement = (f"local = {DATA + 4:#x} known.obj size:0x8\n"
                      f"uninitialized = {DATA + 16:#x} known.obj size:0x4")
        for reconstructed, expected in ((False, 12), (True, 4)):
            entries = self.split(supplement, linker_map, reconstructed).units()[0]["game/known.obj"]
            self.assertEqual(entries["data0"]["size"], expected)
            self.assertEqual(entries["data12"]["size"], expected)
            self.assertEqual(entries["uninitialized"]["section"], ".bss")
        for wrong in (f"extra = {DATA + 4:#x} known.obj size:0xC",
                      f"extra = {DATA + 20:#x} known.obj size:0x8",
                      f"data0 = {DATA + 4:#x} known.obj size:0x4"):
            with self.subTest(wrong=wrong), self.assertRaises(SystemExit):
                self.split(wrong, linker_map).units()

    def test_ambiguous_object_basenames_need_a_qualified_owner(self):
        linker_map = self.linker_map()
        linker_map.symbols[-1] = replace(linker_map.symbols[-1], library="")
        with self.assertRaisesRegex(SystemExit, "qualify known.obj"):
            self.split(f"local = {DATA:#x} known.obj size:0x4", linker_map).units()
        units, _ = self.split(f"local = {DATA:#x} executable/known.obj size:0x4", linker_map).units()
        self.assertIn("local", units["executable/known.obj"])
        self.assertNotIn("local", units["game/known.obj"])

    def test_library_must_be_selected(self):
        self.assert_invalid_symbols(
            f"# supplementary functions\nfunction {TEXT + 8:#x} other/known.obj static wrong_library\n",
            2, "unknown library other",
        )

    def test_literal_between_real_data_pointers(self):
        write_xbe(self.xbe_path, rdata=struct.pack("<III", TEXT, TEXT, TEXT))
        self.xbe = Xbe(self.xbe_path)
        self.assertEqual(self.split("").relocations(1), {RDATA: TEXT, RDATA + 4: TEXT, RDATA + 8: TEXT})
        self.assertEqual(self.split(f"literal {RDATA + 4:#x} {TEXT:#x}").relocations(1),
                         {RDATA: TEXT, RDATA + 8: TEXT})
        self.assert_invalid_symbols(f"literal {RDATA:#x} 0x0", 1, "expected 0x0")
        self.assert_invalid_symbols(f"literal {RDATA + 1:#x} 0x0", 1, "aligned data word")
        self.assert_invalid_symbols(f"literal {TEXT:#x} 0x0", 1, "aligned data word")

    def test_pointer_to_an_unaligned_member_is_specific_to_its_field(self):
        write_xbe(self.xbe_path, rdata=struct.pack("<II", DATA + 1, DATA + 1))
        self.xbe = Xbe(self.xbe_path)
        variable = f"settings = {DATA:#x} known.obj size:0x4\n"
        word = f"{RDATA:#x} {DATA + 1:#x}"
        self.assertEqual(self.split(variable).relocations(1), {})
        self.assertEqual(self.split(variable + "pointer " + word).relocations(1), {RDATA: DATA + 1})
        with self.assertRaisesRegex(SystemExit, "unknown pointer destination"):
            self.split("pointer " + word).relocations(1)
        with self.assertRaisesRegex(SystemExit, "overlaps literal data"):
            self.split(f"pointer {word}\nliteral {word}")
        self.assert_invalid_symbols(f"pointer {RDATA:#x} {DATA:#x}", 1, "expected")

    def test_outside_selects_one_operand_with_the_same_value(self):
        field = TEXT + 9
        directive = f"outside {TEXT + 16:#x} known.obj array +0x4 at {field:#x}"
        split = self.split(directive)
        self.assertEqual(split.outside, {(TEXT + 16, "known.obj", None, field): ("array", 4)})
        self.assertEqual(split.relocations(1), {field: TEXT + 16})
        with self.assertRaisesRegex(SystemExit, "expected .* in wrong.obj"):
            self.split(directive.replace("known.obj", "wrong.obj")).relocations(1)
        with self.assertRaisesRegex(SystemExit, "expected .* in known.obj"):
            self.split(directive.replace(f"{field:#x}", f"{field + 1:#x}")).relocations(1)

    def test_relative_and_absolute_outside_operands_are_distinct(self):
        rule = f"outside {TEXT + 16:#x} known.obj array +0x4"
        self.symbols_path.write_text(f"{rule}\n{rule} in first\n{rule} in first at 0x9\n{rule} at {TEXT + 9:#x}\n")
        self.assertEqual(load_outside(self.symbols_path), {
            (TEXT + 16, "known.obj", name, where): ("array", 4)
            for name, where in ((None, None), ("first", None), ("first", 9), (None, TEXT + 9))
        })

    def test_supplementary_exception_handler_requires_the_jump_target(self):
        for target in (TEXT, TEXT + 0x18):
            xbe, linker_map, _ = self.unwind_fixture(target=target)
            self.xbe = xbe
            linker_map.symbols = [s for s in linker_map.symbols if s.address != THUNK]
            directive = f"function {THUNK:#x} game/known.obj static __ehhandler$example"
            if target == TEXT:
                self.assertEqual(self.split(directive, linker_map).functions[THUNK], 10)
            else:
                self.assert_invalid_symbols(directive, 1, "expected a C++ exception handler", linker_map)

    def test_malformed_function_directives(self):
        for entry in (
            "function 0xG game/local.obj static broken",
            f"function {TEXT + 8:#x} local.obj static broken",
            f"function {TEXT + 8:#x} game/local.obj private broken",
            f"function {TEXT + 8:#x} game/local.obj static",
        ):
            with self.subTest(entry=entry):
                self.assert_invalid_symbols("# supplementary functions\n" + entry + "\n", 2, "expected")

    def test_function_directive_rejects_label_names(self):
        for scope in ("global", "static"):
            with self.subTest(scope=scope):
                self.assert_invalid_symbols(
                    f"function {TEXT + 8:#x} game/local.obj {scope} $L123\n",
                    1, "$L123 is a label",
                )

    def test_supplemental_function_in_text_yc(self):
        extension = " 0001:00000010 00000010H .text$yc CODE\n"
        linker_map = self.linker_map(text_size=8, extra_contributions=extension)
        units, _ = self.split(
            f"function {TEXT + 0x10:#x} executable/public.obj global restored_public\n", linker_map,
        ).units()
        self.assertEqual(units["executable/public.obj"]["restored_public"],
                         {"address": TEXT + 0x10, "size": len(PUBLIC), "scope": "global"})
        self.assert_invalid_symbols(
            f"function {TEXT + 8:#x} game/local.obj static in_gap\n",
            1, "outside .text", self.linker_map(text_size=8, extra_contributions=extension),
        )

    def test_address_must_be_inside_raw_and_mapped_text(self):
        write_xbe(self.xbe_path, text_virtual_size=0x24)
        self.xbe = Xbe(self.xbe_path)
        for address, text_size in (
            (TEXT - 1, 0x20),
            (TEXT + 0x1f, 0x1f),  # inside raw .text, past the linker's contribution
            (TEXT + 0x20, 0x24),  # inside both virtual .text and the contribution, past raw .text
            (RDATA, 0x20),
        ):
            with self.subTest(address=hex(address), text_size=hex(text_size)):
                self.assert_invalid_symbols(
                    f"function {address:#x} game/local.obj static outside\n",
                    1, "outside .text", self.linker_map(text_size=text_size),
                )

    def test_original_config_symbols_files_add_no_function_boundaries(self):
        for folder in bootstrap.versions().values():
            config = bootstrap.ROOT / "config" / folder
            if bootstrap.load_json(config / "config.json").get("reconstructed_map"):
                continue
            with self.subTest(config=folder):
                linker_map = self.linker_map()
                original = linker_map.symbols.copy()
                path = config / "symbols.txt"
                apply_symbol_corrections(path, self.xbe, linker_map, LIBRARIES)
                self.assertEqual(linker_map.symbols, original)
                self.assertTrue(load_extra_symbols(path))

    def unwind_fixture(self, *, magic=0x19930520, table=RDATA, count=1, entries=UNWIND_MAP,
                       action=CLEANUP, target=TEXT):
        # mov eax, FuncInfo; jmp ___CxxFrameHandler
        thunk = struct.pack("<BIBi", 0xB8, table, 0xE9, target - (THUNK + 10))
        text = FIRST.ljust(8, b"\xcc") + thunk.ljust(12, b"\xcc") + PUBLIC.ljust(4, b"\xcc") + LAST
        rdata = struct.pack("<8IiI", magic, count, entries, 0, 0, 0, 0, 0, -1, action)
        write_xbe(self.xbe_path, text=text, rdata=rdata)
        path = self.root / "unwind.map"
        path.write_text(
            f" Timestamp is {TIMESTAMP:08x}\n"
            f" Preferred load address is {PE_BASE:08x}\n"
            " 0001:00000000 00000008H .text CODE\n"
            " 0001:00000008 00000010H .text$x CODE\n"
            " 0001:00000018 00000001H .text$yc CODE\n"
            f" 0001:00000000       ___CxxFrameHandler {TEXT:08x} f crt:frame.obj\n"
            f" 0001:00000008       __ehhandler$example {THUNK:08x} f game:known.obj\n"
            f" 0001:00000018       last {TEXT + 0x18:08x} f game:known.obj\n",
            encoding="ascii",
        )
        return Xbe(self.xbe_path), LinkerMap(path), thunk

    def test_cleanup_action_ends_range_after_the_complete_handler(self):
        xbe, linker_map, thunk = self.unwind_fixture()
        self.assertEqual(unwind_labels(xbe, linker_map), {CLEANUP})
        units, _ = Splitter(xbe, linker_map, {}, LIBRARIES, reconstructed_map=True).units()
        entry = units["game/known.obj"]["__ehhandler$example"]
        self.assertEqual(entry["size"], 10)
        self.assertEqual(xbe.read(entry["address"], entry["size"]), thunk)

    def test_rejects_invalid_unwind_metadata(self):
        for case, fields in (
            ("bad FuncInfo signature", {"magic": 0x19930521}),
            ("FuncInfo outside .rdata", {"table": DATA}),
            ("truncated FuncInfo", {"table": UNWIND_MAP}),
            ("unwind map outside .rdata", {"entries": DATA}),
            ("truncated unwind map", {"count": 2}),
            ("action outside .text$x", {"action": TEXT + 1}),
            ("jump to a different function", {"target": TEXT + 0x18}),
        ):
            with self.subTest(case=case):
                xbe, linker_map, _ = self.unwind_fixture(**fields)
                self.assertEqual(unwind_labels(xbe, linker_map), set())

    def test_unwind_action_cannot_cut_a_handler_instruction(self):
        xbe, linker_map, _ = self.unwind_fixture(action=THUNK + 6)
        splitter = Splitter(xbe, linker_map, {}, LIBRARIES, reconstructed_map=True)
        self.assertGreaterEqual(splitter.functions[THUNK], 10)
        self.assertEqual(unwind_labels(xbe, linker_map), set())


if __name__ == "__main__":
    unittest.main()
