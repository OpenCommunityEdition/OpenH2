"""Asset-free examples of linked operands that an instruction-only comparison can miss."""

import collections
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bootstrap
import check_data
import check_tag_definitions
import match
import verify_matches
from check_data import strict_differences as differences
from coff import Section, Symbol
from name_statics import Compiled, find
from split import DIR32, REL32
from test_split import DATA, RDATA, TEXT, write_xbe
from verify_matches import TU_VERSION, Addresses, check_function, load_addresses, original_xbe, reported_matches, unique_definitions
from xbe import Xbe, load as load_executable


def compiled(symbols, sections):
    with patch("name_statics.Coff", return_value=SimpleNamespace(symbols=symbols, sections=sections)):
        return Compiled("example.obj")


def word(n):
    return struct.pack("<I", n & 0xFFFFFFFF)


class CompiledBytesTest(unittest.TestCase):
    def setUp(self):
        self.path = Path(self.enterContext(tempfile.TemporaryDirectory())) / "example.xbe"
        self.function = Symbol("example", 0, 1, 0x20, 2)

    def check(self, original, code, target=None, *, kind=DIR32, value=None, local=None, names=(), mapping=None, units=None):
        write_xbe(self.path, text=original, rdata=b"test\0")
        entry = {"address": TEXT, "size": len(original)}
        symbols = [self.function]
        relocations = []
        if target is not None:
            symbols.append(target)
            relocations.append((1, 1, kind))
        sections = [Section(".text", code, relocations, len(code), 0)]
        if value is not None:
            sections.append(Section(".rdata", value, [], len(value), 0))
        return check_function(Xbe(self.path), compiled(symbols, sections), self.function, entry, local or {},
                              Addresses(names, units or {}), mapping or {})

    def test_padding_and_instructions(self):
        self.assertEqual(self.check(b"\xc3", b"\xc3\xcc\xcc"), 0)
        for code in (b"", b"\xc3\x90", b"\x90"):
            with self.subTest(code=code), self.assertRaises(ValueError):
                self.check(b"\xc3", code)

    def test_all_checks_use_the_configured_executable(self):
        write_xbe(self.path, text=b"\xc3")
        config = {"executable": "example", "sha256": {"xbe": bootstrap.sha256(self.path)}}
        (self.path.parent / "config.json").write_text(json.dumps(config))
        with patch.object(bootstrap, "ORIG_DIR", self.path.parent), patch.object(bootstrap, "CONFIG_DIR", self.path.parent), \
                patch.object(bootstrap, "VERSION", TU_VERSION):
            self.assertEqual(original_xbe().read(TEXT, 1), b"\xc3")
            write_xbe(self.path, text=b"\x90")
            with self.assertRaisesRegex(SystemExit, "Wrong input XBE"):
                original_xbe()

    def test_strict_verification_rejects_windows_and_non_tu_xbox_configurations(self):
        for version, kind, reason in (("halo07", "exe", "Windows PE is unsupported"),
                                      ("profile", "xbe", "only supported for tu15_debug")):
            config = {"executable": "example", "sha256": {kind: "not needed"}}
            with self.subTest(version=version), patch.object(bootstrap, "VERSION", version), \
                    patch.object(bootstrap, "load_json", return_value=config), self.assertRaisesRegex(SystemExit, reason):
                original_xbe()

    def test_legacy_data_and_tag_tools_keep_normalized_names_for_pe(self):
        write_xbe(self.path, initialized=word(7))
        path = self.path.with_suffix(".exe")
        path.write_bytes(Xbe(self.path).to_pe())
        executable = load_executable(path)
        original_name = "?value@?A0x12345678@"
        compiled_name = "?value@?A0x87654321@"
        entries = {original_name: {"address": DATA, "size": 4, "section": ".data"}}
        (path.parent / "units.json").write_text(json.dumps({"game/example.obj": entries}))
        with patch.object(bootstrap, "SPLIT_DIR", path.parent):
            units, addresses = check_tag_definitions.load_addresses()
        symbols = units["game/example.obj"]
        obj = compiled([Symbol(compiled_name, 0, 1, 0, 3)], [Section(".data", word(7), [], 4, 0)])
        layout = check_data.Layout(units, executable)
        self.assertEqual(check_data.differences(obj, symbols, addresses, executable, layout), ([], 1))
        self.assertEqual(check_data.unmatched(obj, symbols), [])
        self.assertEqual(list(layout.gaps()), [])

    def test_unbuilt_functions_still_have_to_appear_in_the_report(self):
        entries = {"missing": {"address": TEXT, "size": 1, "scope": "global"},
                   "counter": {"section": ".data", "address": DATA, "size": 4, "scope": "static"}}
        fn = {"name": "missing", "size": "1"}
        totals = {"total_code": "1", "total_functions": 1}
        unit = {"functions": [fn], "measures": totals}
        self.assertEqual(reported_matches("demo.obj", entries, unit), [])
        for functions in ([], [fn, fn], [dict(fn, name="other")], [dict(fn, size="2")]):
            with self.subTest(functions=functions), self.assertRaisesRegex(SystemExit, "demo.obj: function inventory"):
                reported_matches("demo.obj", entries, dict(unit, functions=functions))
        for key in ("total_code", "total_functions", "matched_code", "matched_functions"):
            wrong = {**totals, key: 1 - int(totals.get(key, 0))}
            with self.subTest(key=key), self.assertRaisesRegex(SystemExit, "demo.obj: function inventory"):
                reported_matches("demo.obj", entries, dict(unit, measures=wrong))

    def test_single_unit_data_uses_the_same_mapping_and_sizes_as_progress(self):
        write_xbe(self.path, initialized=word(7))
        target = "game/example.obj"
        entries = {"original": {"address": DATA, "size": 4, "section": ".data", "scope": "static"},
                   "__real@3f800000": {"address": RDATA, "size": 4, "section": ".rdata", "scope": "global"},
                   "example": {"address": TEXT, "size": 1, "scope": "global"}}
        self.assertEqual(set(check_data.selected_data(entries)), {"original"})
        self.assertEqual(set(check_data.selected_data(entries, all_symbols=True)), {"original", "__real@3f800000"})
        symbol = Symbol("compiled", 0, 1, 0, 3)
        obj = compiled([symbol], [Section(".data", word(7), [], 4, 0)])
        with patch.object(bootstrap, "VERSION", TU_VERSION), patch("name_statics.Compiled", return_value=obj), \
                patch.object(check_data, "load_strict_addresses", return_value=({target: entries}, Addresses([], {}))), \
                patch.object(check_data, "original_xbe", return_value=Xbe(self.path)):
            self.assertEqual(match.data_differences("example.obj", target), ["original is missing in ours"])
            mapping = {"original": "compiled"}
            self.assertEqual(match.data_differences("example.obj", target, mapping), [])
            with patch.object(check_data, "data_sizes", return_value={symbol: 8}):
                self.assertEqual(match.data_differences("example.obj", target, mapping),
                                 ["compiled: compared 4 of 8 expected bytes"])

    def test_verifies_a_mapped_match_from_the_temporary_progress_project(self):
        write_xbe(self.path, text=b"\xc3")
        folder = self.path.parent / "progress"
        targets = self.path.parent / "target"
        unit_name = "game/example"
        target = "game/example.obj"
        unit = {"name": unit_name, "target_path": f"../target/{target}", "base_path": "../obj/example.obj",
                "symbol_mappings": {"linked_example": self.function.name}}
        entries = {"linked_example": {"address": TEXT, "size": 1, "scope": "global"}}
        matched = {"matched_functions": 1, "matched_code": 1}
        rows = [{"name": "linked_example", "size": "1", "fuzzy_match_percent": 100}]
        report = {"measures": matched, "units": [
            {"name": unit_name, "measures": {**matched, "total_functions": 1, "total_code": 1}, "functions": rows}
        ]}
        address_data = {target: entries}, Addresses([], {})
        obj = compiled([self.function], [Section(".text", b"\xc3", [], 1, 0)])
        with patch.object(bootstrap, "TARGET_DIR", targets), \
                patch.object(verify_matches, "original_xbe", return_value=Xbe(self.path)), \
                patch.object(verify_matches, "load_addresses", return_value=address_data), \
                patch.object(verify_matches, "Compiled", return_value=obj) as load_object, \
                patch("sys.stdout", new_callable=io.StringIO) as out:
            verify_matches.verify({"units": [unit]}, report, folder)
            load_object.assert_called_once_with(folder / unit["base_path"])
            self.assertIn("1 functions, 1 bytes, 0 compiler relocations", out.getvalue())

    def test_bytes_alone_do_not_establish_a_functions_section_or_linkage(self):
        write_xbe(self.path, text=b"\xc3")
        entry = {"address": TEXT, "size": 1, "scope": "global"}
        for name, storage, reason in ((".data", 2, "expected code"), (".text", 3, "expected global linkage")):
            symbol = self.function._replace(storage=storage)
            obj = compiled([symbol], [Section(name, b"\xc3", [], 1, 0)])
            with self.subTest(name=name, storage=storage), self.assertRaisesRegex(ValueError, reason):
                check_function(Xbe(self.path), obj, symbol, entry, {}, Addresses([], {}), {})

    def test_relative_call_uses_the_public_target_and_signed_addend(self):
        code = b"\xe8" + word(-2) + b"\xc3"
        original = b"\xe8" + word(0x10 - 5 - 2) + b"\xc3"
        target = Symbol("callee", 0, 0, 0x20, 2)
        names = [{"name": "callee", "addr": TEXT + offset, "public": public}
                 for offset, public in ((0x10, True), (0x20, False))]
        self.assertEqual(self.check(original, code, target, kind=REL32, names=names), 1)
        names[1]["public"] = True
        with self.assertRaisesRegex(ValueError, "cannot resolve callee"):
            self.check(original, code, target, kind=REL32, names=names)

    def test_external_call_cannot_bind_to_a_static_namesake(self):
        original = b"\xe8" + word(0x10 - 5)
        code = b"\xe8" + bytes(4)
        target = Symbol("callee", 0, 0, 0x20, 2)
        local = {"callee": {"address": TEXT + 0x10, "scope": "static"}}
        names = [{"name": "callee", "addr": TEXT + 0x10, "public": False}]
        with self.assertRaisesRegex(ValueError, "cannot resolve callee"):
            self.check(original, code, target, kind=REL32, names=names, units={"other.obj": local})
        names.append({"name": "callee", "addr": TEXT + 0x20, "public": True})
        with self.assertRaisesRegex(ValueError, "cannot resolve callee"):
            self.check(original, code, target, kind=REL32, names=names, local=local)
        units = {"other.obj": {"callee": {"address": TEXT + 0x10, "scope": "global"}}}
        self.assertEqual(self.check(original, code, target, kind=REL32, units=units), 1)
        with self.assertRaisesRegex(ValueError, "cannot resolve callee"):
            self.check(original, code, target, kind=REL32, units=units, names=names)

    def test_private_definitions_cannot_use_another_units_address(self):
        symbol = Symbol("counter", 0, 2, 0, 3)
        names = [{"name": "counter", "addr": DATA, "public": False}]
        with self.assertRaisesRegex(ValueError, "cannot resolve counter"):
            self.check(b"\xa1" + word(DATA), b"\xa1" + bytes(4), symbol, value=b"", names=names)

    def test_defined_symbol_must_agree_with_local_linkage(self):
        for scope, storage in (("static", 2), ("global", 3)):
            local = {"counter": {"address": DATA, "scope": scope}}
            symbol = Symbol("counter", 0, 2, 0, storage)
            with self.subTest(scope=scope), self.assertRaisesRegex(ValueError, "cannot resolve counter"):
                self.check(b"\xa1" + word(DATA), b"\xa1" + bytes(4), symbol, value=b"", local=local)

    def test_absolute_symbols_use_the_coff_value_in_code_and_data(self):
        absolute = Symbol("offset", DATA + 4, -1, 0, 2)
        names = [{"name": "offset", "addr": DATA, "public": True}]
        self.assertEqual(self.check(b"\xa1" + word(DATA + 6), b"\xa1" + word(2), absolute), 1)
        with self.assertRaisesRegex(ValueError, "cannot resolve offset"):
            self.check(b"\xa1" + word(DATA), b"\xa1" + bytes(4), absolute, names=names)
        write_xbe(self.path, initialized=word(DATA))
        entries = {"ptr": {"address": DATA, "size": 4, "section": ".data"}}
        obj = compiled([Symbol("ptr", 0, 1, 0, 3), absolute], [Section(".data", word(0), [(0, 1, DIR32)], 4, 0)])
        found, count, unknown, _ = differences(obj, entries, Addresses(names, {}), Xbe(self.path))
        self.assertEqual((found[0][:3], count, unknown), (("ptr", DATA, 0), 1, {}))

    def test_folded_reference_needs_a_definition_in_this_object(self):
        names = [{"name": "alias", "addr": TEXT + 0x10, "public": False}]
        local = {"compare": {"address": TEXT + 0x10, "scope": "static"}}
        aliases = {"compare": "alias"}
        addresses = Addresses(names, {"part.obj": local}, aliases)
        target = Symbol("alias", 0, 0, 0x20, 2)
        definition = Symbol("compare", 0, 2, 0x20, 3)
        caller = Section(".text", b"\xe8" + bytes(4), [(1, 1, REL32)], 5, 0)
        obj = compiled([self.function, target, definition], [caller, Section(".text", b"\xc3", [], 1, 0)])
        write_xbe(self.path, text=b"\xe8" + word(0x10 - 5))
        entry = {"address": TEXT, "size": 5}
        with self.assertRaisesRegex(ValueError, "cannot resolve alias"):
            check_function(Xbe(self.path), obj, self.function, entry, local, addresses, {})
        folded = addresses.folded_locals(obj, local)
        self.assertEqual(check_function(Xbe(self.path), obj, self.function, entry, local, addresses, {}, folded), 1)
        self.assertEqual(addresses.folded_locals(compiled([target], []), local), {})
        self.assertEqual(addresses.folded_locals(obj, {"compare": {"address": TEXT + 8}}), {})
        self.assertEqual(Addresses(names, {}).folded_locals(obj, local), {})

    def test_folded_callback_pointer_still_checks_the_displacement(self):
        address = TEXT + 0x10
        write_xbe(self.path, initialized=word(address))
        names = [{"name": "alias", "addr": address, "public": False}]
        local = {"compare": {"address": address, "scope": "static"},
                 "callback": {"address": DATA, "size": 4, "section": ".data", "scope": "static"}}
        directory = self.path.parent
        (directory / "units.json").write_text(json.dumps({"part.obj": local}))
        (directory / "delink.json").write_text(json.dumps({"names": names}))
        (directory / "folded.json").write_text(json.dumps({"compare": "alias"}))
        with patch.object(bootstrap, "SPLIT_DIR", directory):
            units, addresses = load_addresses()
        self.assertEqual(units["part.obj"], local)
        pointer = Symbol("callback", 0, 1, 0, 3)
        target = Symbol("alias", 0, 0, 0x20, 2)
        proc = Symbol("compare", 0, 2, 0x20, 3)
        for addend, definition in ((0, proc), (1, proc), (1, None), (1, proc._replace(storage=2))):
            with self.subTest(addend=addend, definition=definition):
                obj = compiled([pointer, target, definition], [Section(".data", word(addend), [(0, 1, DIR32)], 4, 0),
                                                               Section(".text", b"\xc3", [], 1, 0)])
                found, count, unresolved, _ = differences(obj, local, addresses, Xbe(self.path))
                self.assertEqual(count, 1)
                self.assertEqual(unresolved, {} if definition == proc else {"callback": 1})
                self.assertEqual(bool(found), definition == proc and addend != 0)

    def test_exception_chain_has_a_fixed_absolute_offset(self):
        symbol = Symbol("__except_list", 0, 0, 0, 2)
        names = [{"name": "__except_list", "addr": 0, "public": False}]
        self.assertEqual(self.check(b"\xa1" + bytes(4), b"\xa1" + bytes(4), symbol, names=names), 1)
        names[0]["addr"] = DATA
        with self.assertRaisesRegex(ValueError, "cannot resolve __except_list"):
            self.check(b"\xa1" + word(DATA), b"\xa1" + bytes(4), symbol, names=names)

    def test_local_pointer_and_mapping(self):
        original = b"\xa1" + word(DATA + 3) + b"\xc3"
        code = b"\xa1" + word(3) + b"\xc3"
        target = Symbol("ours", 0, 2, 0, 3)
        local = {"theirs": {"address": DATA}}
        self.assertEqual(self.check(original, code, target, value=b"", local=local, mapping={"ours": "theirs"}), 1)
        with self.assertRaisesRegex(ValueError, "cannot resolve"):
            self.check(original, code, target, value=b"", local=local)

    def test_jump_table_label_uses_its_offset_in_the_function(self):
        code = b"\x68" + bytes(4) + b"\xc3"
        original = b"\x68" + word(TEXT + 5) + b"\xc3"
        label = Symbol("$L42", 5, 1, 0, 6)
        self.assertEqual(self.check(original, code, label), 1)
        with self.assertRaisesRegex(ValueError, r"cannot resolve \$L42"):
            self.check(original, code, label._replace(value=4))

    def test_adjacent_function_label_cannot_use_the_callers_address(self):
        code = b"\x68" + bytes(4) + b"\xc3\xcc\xcc\x90\xc3"
        label = Symbol("$L7", 9, 1, 0, 6)
        other = Symbol("other", 8, 1, 0x20, 3)
        obj = compiled([self.function, label, other], [Section(".text", code, [(1, 1, DIR32)], len(code), 0)])
        write_xbe(self.path, text=b"\x68" + word(TEXT + 9) + b"\xc3")
        entry = {"address": TEXT, "size": 6}
        local = {"example": entry, "other": {"address": TEXT + 16, "size": 2}}
        with self.assertRaisesRegex(ValueError, r"\$L7 lies outside example"):
            check_function(Xbe(self.path), obj, self.function, entry, local, Addresses([], {}), {})

    def test_same_named_definitions_are_ambiguous(self):
        with self.assertRaisesRegex(ValueError, "ambiguous definition for example"):
            unique_definitions([self.function, self.function._replace(section=2)])
        write_xbe(self.path, initialized=word(1) + word(2))
        entries = {"value": {"address": DATA, "size": 4, "section": ".data"},
                   f"value@{DATA + 4:08X}": {"address": DATA + 4, "size": 4, "section": ".data"}}
        symbols = [Symbol("value", i, 1, 0, 3) for i in (0, 4)]
        obj = compiled(symbols, [Section(".data", word(1) * 2, [], 8, 0)])
        with self.assertRaisesRegex(ValueError, "ambiguous definition for value"):
            differences(obj, entries, Addresses([], {}), Xbe(self.path))

    def test_pooled_suffix_requires_identical_bytes_even_when_named(self):
        original = b"\x68" + word(RDATA + 1) + b"\xc3"
        code = b"\x68" + bytes(4) + b"\xc3"
        literal = Symbol("??_C@literal", 0, 2, 0, 2)
        self.assertEqual(self.check(original, code, literal, value=b"est\0"), 1)
        names = [{"name": literal.name, "addr": RDATA + 1, "public": True}]
        for wrong in (b"old\0", b"est!\0", b"est", b"est\0extra\0"):
            with self.subTest(wrong=wrong), self.assertRaisesRegex(ValueError, "cannot resolve"):
                self.check(original, code, literal, value=wrong, names=names)
        with self.assertRaisesRegex(ValueError, "cannot resolve"):
            self.check(original, code, literal._replace(name="??_C@_05TEST@est@"), value=b"est\0")

    def test_embedded_string_nul_does_not_hide_a_short_comparison(self):
        write_xbe(self.path, rdata=b"a\0b\0")
        symbol = Symbol("??_C@_03TEST@a@", 0, 1, 0, 2)
        for size, raw in ((4, b"a\0c\0"), (2, b"a\0c\0"), (4, b"a\0")):
            obj = compiled([symbol], [Section(".rdata", raw, [], len(raw), 0)])
            entries = {symbol.name: {"address": RDATA, "size": size, "section": ".rdata"}}
            found, count, _, partial = differences(obj, entries, Addresses([], {}), Xbe(self.path), all_symbols=True)
            with self.subTest(size=size, raw=raw):
                self.assertEqual(count, 1)
                if size == len(raw) == 4:
                    self.assertEqual(found[0][0], symbol.name)
                else:
                    self.assertEqual(partial, {symbol.name: (2, 4)})

    def test_real_literal_must_have_its_full_bit_pattern(self):
        original = b"\xa1" + word(RDATA)
        code = b"\xa1" + bytes(4)
        literal = Symbol("__real@74736574", 0, 2, 0, 2)
        self.assertEqual(self.check(original, code, literal, value=b"test"), 1)
        with self.assertRaisesRegex(ValueError, "cannot resolve"):
            self.check(original, code, literal, value=b"tes")
        with self.assertRaisesRegex(ValueError, "cannot resolve"):
            self.check(original, code, literal._replace(name="__real@74736575"), value=b"test")

    def test_pooled_local_real_requires_a_matching_literal(self):
        original = b"\xa1" + word(RDATA) + b"\xc3"
        code = b"\xa1" + bytes(4) + b"\xc3"
        target = Symbol("_constant", 0, 2, 0, 3)
        names = [{"name": "__real@74736574", "addr": RDATA, "public": True}]
        self.assertEqual(self.check(original, code, target, value=b"test", names=names), 1)
        known = {"_constant": {"address": RDATA + 4, "scope": "static"}}
        with self.assertRaisesRegex(ValueError, "cannot resolve _constant"):
            self.check(original, code, target, value=b"test", names=names, local=known)
        for value, known in ((b"text", names), (b"test", [])):
            with self.subTest(value=value, known=known), self.assertRaisesRegex(ValueError, "cannot resolve"):
                self.check(original, code, target, value=value, names=known)

    def test_relocations_must_fit_the_function(self):
        for kind in (DIR32, REL32, 0):
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "invalid relocation"):
                self.check(b"\x68\0", b"\x68\0", Symbol("variable", 0, 0, 0, 2), kind=kind)

    def test_relocations_cannot_overlap_or_point_at_padding(self):
        target = Symbol("variable", 0, 0, 0, 2)
        code = b"\x68" + bytes(4) + b"\xc3"
        write_xbe(self.path, text=b"\x68" + word(DATA) + b"\xc3")
        original = Xbe(self.path)
        entry = {"address": TEXT, "size": len(code)}
        addresses = Addresses([{"name": "variable", "addr": DATA, "public": True}], {})
        for index, offset in ((1, 1), (1, 2), (1, 6), (2, 1), (3, 1)):
            with self.subTest(index=index, offset=offset):
                relocs = [(offset, index, DIR32)]
                if index == 1:
                    relocs.append((1, index, DIR32))
                section = Section(".text", code + b"\xcc" * 4, relocs, 10, 0)
                obj = compiled([self.function, target, None], [section])
                with self.assertRaisesRegex(ValueError, "invalid (relocation|symbol index)"):
                    check_function(original, obj, self.function, entry, {}, addresses, {})

    def test_function_must_be_backed_by_file_bytes(self):
        write_xbe(self.path, text=b"\x90", text_virtual_size=8)
        obj = compiled([self.function], [Section(".text", b"\x90\0", [], 2, 0)])
        for address, size in ((TEXT, 2), (TEXT, 0), (DATA, 1)):
            with self.subTest(address=address, size=size), self.assertRaisesRegex(ValueError, "function range"):
                check_function(Xbe(self.path), obj, self.function, {"address": address, "size": size},
                               {}, Addresses([], {}), {})

    def test_unknown_data_pointers_are_reported_separately(self):
        write_xbe(self.path, initialized=word(TEXT) + word(TEXT + 8))
        symbols = [Symbol("callbacks", 0, 1, 0, 3), Symbol("first", 0, 0, 0x20, 2),
                   Symbol("last", 0, 0, 0x20, 2)]
        section = Section(".data", bytes(8), [(0, 1, DIR32), (4, 2, DIR32)], 8, 0)
        local = {"callbacks": {"address": DATA, "size": 8, "section": ".data"}}
        obj = compiled(symbols, [section])
        names = [{"name": "first", "addr": TEXT, "public": True}, {"name": "last", "addr": TEXT + 8, "public": False}]
        checked = collections.Counter()
        found, count, unknown, partial = differences(obj, local, Addresses(names, {}), Xbe(self.path), checked_bytes=checked)
        self.assertEqual((found, count, unknown, partial), ([], 1, {"callbacks": 1}, {}))
        self.assertEqual(checked, {".data": 4})
        names[1].update(public=True, addr=TEXT)
        found, _, unknown, _ = differences(obj, local, Addresses(names, {}), Xbe(self.path))
        self.assertEqual(unknown, {})
        self.assertEqual(found[0][:3], ("callbacks", DATA, 4))

    def test_checked_bytes_exclude_padding_but_include_zero_initialization(self):
        write_xbe(self.path, initialized=b"\x01\0\0\0", data_virtual_size=12)
        symbols = [Symbol("enabled", 0, 1, 0, 3), Symbol("values", 0, 2, 0, 3)]
        sections = [Section(".data", word(1), [], 4, 0), Section(".bss", b"", [], 8, 0)]
        entries = {"enabled": {"address": DATA, "size": 4, "section": ".data"},
                   "values": {"address": DATA + 4, "size": 8, "section": ".bss"}}
        checked = collections.Counter()
        with patch("check_data.data_sizes", return_value={symbols[0]: 1, symbols[1]: 8}):
            result = differences(compiled(symbols, sections), entries, Addresses([], {}), Xbe(self.path),
                                 checked_bytes=checked)
        self.assertEqual(result, ([], 2, {}, {}))
        self.assertEqual(checked, {".data": 1, ".bss": 8})

    def test_mapped_data_still_checks_bytes_and_pointer_addends(self):
        write_xbe(self.path, initialized=word(1) + word(DATA + 2))
        symbols = [Symbol("local_scope", 0, 1, 0, 3)]
        obj = compiled(symbols, [Section(".data", word(0) + word(3), [(4, 0, DIR32)], 8, 0)])
        entries = {"original_scope": {"address": DATA, "size": 8, "section": ".data"}}
        found, count, unknown, _ = differences(obj, entries, Addresses([], {}), Xbe(self.path),
                                                {"original_scope": "local_scope"})
        self.assertEqual((count, unknown), (1, {}))
        self.assertEqual(sorted(row[2] for row in found), [0, 4])

    def test_data_section_and_linkage_are_independent_of_initial_value(self):
        write_xbe(self.path, initialized=bytes(12))
        symbols = [Symbol("ours", 0, 1, 0, 3), Symbol("table", 0, 2, 0, 2), Symbol("same", 4, 2, 0, 3)]
        obj = compiled(symbols, [Section(".bss", b"", [], 4, 0), Section(".data", bytes(8), [], 8, 0)])
        entries = {name: {"address": DATA + 4 * i, "size": 4, "section": ".data", "scope": "static"}
                   for i, name in enumerate(("theirs", "table", "same"))}
        layout = {}
        result = differences(obj, entries, Addresses([], {}), Xbe(self.path), {"theirs": "ours"}, layout=layout)
        self.assertEqual(result, ([], 3, {}, {}))
        self.assertEqual(layout, {"theirs": (("static", ".data"), ("static", ".bss")),
                                  "table": (("static", ".data"), ("global", ".data"))})

    def test_one_mapped_definition_cannot_count_twice(self):
        write_xbe(self.path, initialized=bytes(8))
        entries = {name: {"address": DATA + 4 * i, "size": 4, "section": ".data"}
                   for i, name in enumerate(("first", "second"))}
        obj = compiled([Symbol("first", 0, 1, 0, 3), Symbol("second", 4, 1, 0, 3)],
                       [Section(".data", bytes(8), [], 8, 0)])
        with self.assertRaisesRegex(ValueError, "duplicate comparison for second"):
            differences(obj, entries, Addresses([], {}), Xbe(self.path), {"first": "second"})
        result = differences(obj, entries, Addresses([], {}), Xbe(self.path), {"first": "absent"})
        self.assertEqual(result, ([], 1, {}, {}))

    def test_only_selected_definitions_must_have_unique_names(self):
        write_xbe(self.path, initialized=word(7))
        names = [Symbol("unmapped", 0, i, 0, 3) for i in (1, 2)]
        sections = [Section(".data", word(i), [], 4, 0) for i in (1, 2, 7)]
        obj = compiled([*names, Symbol("ours", 0, 3, 0, 3)], sections)
        local = {"original": {"address": DATA, "size": 4, "section": ".data", "scope": "static"}}
        args = obj, local, Addresses([], {}), Xbe(self.path)
        self.assertEqual(differences(*args, {"original": "ours"}), ([], 1, {}, {}))
        with self.assertRaisesRegex(ValueError, "ambiguous definition for unmapped"):
            differences(*args, {"original": "unmapped"})

    def test_section_relative_data_pointer_uses_its_own_definition(self):
        write_xbe(self.path, initialized=word(DATA + 9) + word(0) + word(22))
        symbols = [Symbol(".data", 0, 1, 0, 3), Symbol("ptr", 0, 1, 0, 3), Symbol("n", 4, 1, 0, 3)]
        obj = compiled(symbols, [Section(".data", word(5) + word(22), [(0, 0, DIR32)], 8, 0)])
        entries = {"ptr": {"address": DATA, "size": 4, "section": ".data"},
                   "n": {"address": DATA + 8, "size": 4, "section": ".data"}}
        self.assertEqual(differences(obj, entries, Addresses([], {}), Xbe(self.path)), ([], 2, {}, {}))

    def test_all_symbols_includes_template_constants_and_guards(self):
        write_xbe(self.path, initialized=word(128) + word(1))
        names = ["?MAX_COUNT@?$array@@2JB", "?$S1@?1??example@@YAXXZ@4IA"]
        entries = {n: {"address": DATA + 4 * i, "size": 4, "section": ".data"} for i, n in enumerate(names)}
        obj = compiled([Symbol(n, 4 * i, 1, 0, 2) for i, n in enumerate(names)],
                       [Section(".data", word(128) + word(0), [], 8, 0)])
        args = obj, entries, Addresses([], {}), Xbe(self.path)
        self.assertEqual(differences(*args), ([], 0, {}, {}))
        found, count, _, _ = differences(*args, all_symbols=True)
        self.assertEqual((count, len(found), found[0][0]), (2, 1, names[1]))

    def test_data_string_pointer_requires_the_original_contents_and_displacement(self):
        symbols = [Symbol("label", 0, 1, 0, 3), Symbol("??_C@text", 0, 2, 0, 2)]
        sections = [Section(".data", word(1), [(0, 1, DIR32)], 4, 0), Section(".rdata", b"abc\0", [], 4, 0)]
        entries = {"label": {"address": DATA, "size": 4, "section": ".data"}}
        for contents, offset, ok in ((b"abc\0", 1, True), (b"abc\0", 0, False), (b"abc", 1, False),
                                     (b"xyz\0", 1, False)):
            with self.subTest(contents=contents, offset=offset):
                write_xbe(self.path, rdata=contents, initialized=word(RDATA + offset))
                found, count, _, _ = differences(compiled(symbols, sections), entries, Addresses([], {}), Xbe(self.path))
                self.assertEqual((not found, count), (ok, 1))

    def test_malformed_data_relocations_do_not_hide_bad_values(self):
        symbols = [Symbol("label", 0, 1, 0, 3), Symbol("variable", 0, 0, 0, 2)]
        entries = {"label": {"address": DATA, "size": 4, "section": ".data"}}
        write_xbe(self.path, initialized=word(DATA))
        for relocs in ([(1, 1, DIR32)], [(0, 1, REL32)], [(0, 1, DIR32)] * 2, [(0, 2, DIR32)]):
            obj = compiled(symbols, [Section(".data", word(0), relocs, 4, 0)])
            with self.subTest(relocs=relocs), self.assertRaisesRegex(ValueError, "invalid (data relocation|symbol index)"):
                differences(obj, entries, Addresses([], {}), Xbe(self.path))

    def test_inferred_boundary_can_cut_through_a_valid_pointer(self):
        table = Symbol("table", 0, 1, 0, 3)
        target = Symbol("label", DATA, -1, 0, 2)
        obj = compiled([table, target], [Section(".data", word(9) + word(0), [(4, 1, DIR32)], 8, 0)])
        write_xbe(self.path, initialized=word(9) + word(DATA))
        for size in (5, 6, 7):
            entries = {"table": {"address": DATA, "size": size, "section": ".data"}}
            checked = collections.Counter()
            with self.subTest(size=size), patch("check_data.data_sizes", return_value={table: 8}):
                result = differences(obj, entries, Addresses([], {}), Xbe(self.path), checked_bytes=checked)
                self.assertEqual(result, ([], 1, {"table": 1}, {"table": (4, 8)}))
                self.assertEqual(checked, {".data": 4})

    def test_known_array_does_not_include_the_next_initial_value(self):
        original = b"\xa1" + word(DATA + 1) + b"\xc3"
        write_xbe(self.path, text=original, initialized=b"\x01\x02\x03\0")
        owner = "game/input.obj"
        symbols = [self.function, Symbol("_buttons", 0, 2, 0, 3)]
        text = Section(".text", b"\xa1" + word(1) + b"\xc3", [(1, 1, DIR32)], len(original), 0)
        units = {owner: {"example": {"address": TEXT, "size": len(original)}}}
        known = {DATA: ("_buttons", "input.obj", 2)}
        for value, matches in ((b"\x01\x02", True), (b"\x01\0", False)):
            data = Section(".data", value + b"\0\0", [], 4, 0)
            with self.subTest(value=value), patch("sys.stdout", new_callable=io.StringIO) as out:
                obj = compiled(symbols, [text, data])
                self.assertEqual(find(obj, owner, {"names": {}}, units, Xbe(self.path), known), {})
                self.assertEqual("value differs" not in out.getvalue(), matches)


if __name__ == "__main__":
    unittest.main()
