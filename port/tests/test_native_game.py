"""Guard the distinction between a working inventory and a working game."""

import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from boot_symbols import ENTRY, PROFILE, SOURCE, TARGET, enum_headers, inputs, read_symbols
from check_x86 import compiler
from native_game import (ENUMS, TU_SOURCE, accept_build, build_game, changes, check_regressions, cseries_definitions,
                         check_release_callers, compile_game, path_definitions, select_sources, tu_inputs)
from native_progress import compiled, tables
from native_sources import ASYNC, MANIFEST


class NativeGame(unittest.TestCase):
    def test_tu_game_manifest(self):
        units, host = tu_inputs()
        self.assertEqual(len(units), 810)
        self.assertEqual(units[ENTRY]["group"], "executable")
        self.assertTrue(all(set(unit) == {"group", "tu_object"} for unit in units.values()))
        self.assertEqual(host, MANIFEST["host"] + MANIFEST["files"] +
                         ["src/xbox/physical_memory.cpp", f"src/{TARGET}/physical_pages.cpp",
                          "src/xbox/system_pages.cpp", f"src/{TARGET}/system_pages.cpp",
                          f"src/{TARGET}/system.cpp",
                          f"src/{TARGET}/code_pages.cpp", "src/xbox/title_launch.cpp", "src/xbox/xmem.cpp",
                          "src/xbox/secure_signature.cpp", "src/xbox/shell_storage.cpp",
                          "src/files/player_storage.cpp", "src/saved_games/saved_game_io.cpp",
                          "src/files/file_references.cpp", "src/files/font_files.cpp"] +
                         (["src/linux/threads.cpp"] if TARGET == "linux" else []))
        with patch("native_game.TU_MANIFEST", PROFILE), self.assertRaises(ValueError):
            tu_inputs()

    def test_tu_game_rejects_foreign_host_units(self):
        with patch("native_game.HOST", ["../versions/02.09.27.09809/source/cseries/cseries.cpp"]):
            with self.assertRaisesRegex(ValueError, "port sources"):
                tu_inputs()

    def test_progress_requires_full_tu_objects_from_one_revision(self):
        units = {"a": {"tu_object": "a.obj"}, "b": {"tu_object": "b.obj"}}
        report = dict(configuration="tu15_debug", target="windows-x86", revision="a",
                      units={"a": units["a"], "b": dict(units["b"], blocked={})},
                      objects={"0": "a", "1": "src/files/dvd.cpp"})
        self.assertEqual(compiled(report, "windows-x86", units), {"a"})
        for invalid in (dict(units={**report["units"], "a": dict(units["a"], replacement="port.cpp")}),
                        dict(configuration="sep27"), dict(target="linux-x86"), dict(units={"a": units["a"]}),
                        dict(objects={}), dict(objects={"0": "a", "1": "a"}), dict(objects={"0": "b"})):
            with self.assertRaises(ValueError):
                compiled(dict(report, **invalid), "windows-x86", units)
        with self.assertRaisesRegex(ValueError, "same revision"):
            tables(report, dict(report, revision="b"))

    def test_progress_groups_top_level_files_under_source_root(self):
        units = {"headers.cpp": {"tu_object": "headers.obj"}, "game/a.cpp": {"tu_object": "a.obj"}}
        report = dict(configuration="tu15_debug", revision="same", target="windows-x86",
                      units=units, objects={"0": "headers.cpp", "1": "game/a.cpp"})
        with patch("native_progress.tu_inputs", return_value=(units, [])), patch("sys.stdout", io.StringIO()) as out:
            tables(report, dict(report, target="linux-x86"))
        self.assertIn("| `.` |", out.getvalue())
        self.assertNotIn("headers.cpp", out.getvalue())

    def test_no_symbol_comparison_without_both_links(self):
        before = dict(revision="old", compiler="clang", linker="lld", stdlib="stl", flags={}, schema=1,
                      configuration="tu15_debug", target="windows-x86", units={ENTRY: {}},
                      link=dict(status="failed", errors=[], unresolved=["missing"]))
        blocked = dict(before, units={ENTRY: {"blocked": {}}}, link=dict(status="blocked", errors=[], unresolved=[]))
        for old, new in ((before, blocked), (blocked, before), (blocked, blocked)):
            self.assertIsNone(changes(old, new)["unresolved"])
        self.assertEqual(changes(blocked, before)["blocked"]["resolved"], [ENTRY])

    def test_release_checks_require_a_separate_tu_inventory(self):
        with self.assertRaises(ValueError):
            build_game(False, None, check_release=True)
        with self.assertRaises(ValueError):
            build_game(True, None, verify_sep27=True, check_release=True)

    def test_tu_release_flags(self):
        with tempfile.TemporaryDirectory() as temp, patch("native_game.check_tu_zlib"):
            directory = Path(temp)
            for release in (False, True):
                _, flags = compile_game(directory, {}, [], directory, directory, False, release=release)
                for command in flags.values():
                    self.assertIn("-O2" if release else "-O1", command)
                    self.assertEqual("-DNDEBUG" in command, release)
                for define in ("-DDEBUG", "-DASSERTS_ENABLED", "-DHK_DEBUG"):
                    self.assertEqual(define in flags["cpp"], not release)

    @patch("sys.stdout", new_callable=io.StringIO)
    def test_release_rejects_new_blockers_by_path(self, output):
        units = {ENTRY: {"blocked": {}}, "other.cpp": {"blocked": {}}}
        with patch("native_game.tu_inputs", return_value=(units, [])), \
                patch("native_game.compile_game", return_value=({}, {"cpp": []})) as compile_units, \
                patch("native_game.link_game") as link, \
                patch("native_game.check_tu_callers") as callers:
            with self.assertRaisesRegex(SystemExit, "other.cpp"):
                check_release_callers(set(), None, None, None, None)
            callers.assert_not_called()
            with self.assertRaisesRegex(SystemExit, ENTRY):
                check_release_callers({"other.cpp"}, None, None, None, None)
            callers.assert_not_called()
            link.assert_not_called()
            del units[ENTRY]["blocked"]
            result = dict(status="failed", unresolved=["missing"], errors=["duplicate"])
            link.return_value = None, result
            with self.assertRaisesRegex(SystemExit, "duplicate"):
                check_release_callers({"other.cpp"}, None, None, None, None)
            callers.assert_not_called()
            result["errors"].clear()
            check_release_callers({"other.cpp"}, None, None, None, None)
            self.assertTrue(compile_units.call_args.kwargs["release"])
            callers.assert_called_once()
            self.assertIn("Isolated callers only", output.getvalue())

    def test_tu_must_reach_the_linker(self):
        report = dict(configuration="tu15_debug", units={ENTRY: {"blocked": {}}},
                      link=dict(status="blocked", errors=[], unresolved=[]))
        for report_only in (True, False):
            with self.assertRaises(SystemExit):
                accept_build(report, report_only)
        with self.assertRaisesRegex(SystemExit, ENTRY):
            check_regressions(report)

    def test_tu_checks_exact_entry_symbols_separately(self):
        name = "?rasterizer_preinitialize@@YA_NXZ" if TARGET == "windows" else "_Z24rasterizer_preinitializev"
        symbols = {name: dict(callers=[ENTRY])}
        report = dict(configuration="tu15_debug", units={}, link=dict(unresolved=symbols))
        check_regressions(report)
        with self.assertRaisesRegex(SystemExit, "entry references"):
            check_regressions(dict(report, configuration="sep27"))
        symbols[name + "_other"] = dict(callers=[ENTRY])
        with self.assertRaisesRegex(SystemExit, "entry references"):
            check_regressions(report)

    def test_sep27_verification_sources(self):
        units, host = inputs()
        files = select_sources(units, host)
        self.assertEqual(len(units), 788)
        self.assertIn(ENTRY, units)
        self.assertIn("shell/xbox/shell_xbox.cpp", units)
        self.assertEqual({p: u["replacement"] for p, u in units.items() if "replacement" in u},
                         {"cseries/async.cpp": ASYNC,
                          "memory/secure_signature.cpp": "src/xbox/secure_signature.cpp",
                          "cseries/runtime_state_windows.cpp": "src/cseries/runtime_state.cpp"})
        self.assertEqual(files.count(ASYNC), 1)
        self.assertEqual(files.count("src/cseries/system_memory.cpp"), 1)
        self.assertTrue(set(MANIFEST["files"]) <= set(files))
        self.assertTrue(all(p.startswith("src/") for p in files))
        with self.assertRaises(ValueError):
            select_sources(units, host + ["tests/desktop_host.cpp"])
        with self.assertRaises(ValueError):
            select_sources(units, host + ["src/../" + host[0]])

    def test_profile_cannot_import_a_tu_source(self):
        with tempfile.TemporaryDirectory() as temp:
            manifest = Path(temp) / "objects.json"
            manifest.write_text('{"shell":{"objects":{"versions/02.09.27.09809/source/../../'
                                '02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp":"shell.obj"}}}')
            with patch("boot_symbols.PROFILE", manifest), self.assertRaises(ValueError):
                inputs()

    def test_partial_units_retire_independently(self):
        cseries = "cseries/cseries.cpp"
        threads = "cseries/threads_windows.cpp"
        for compiled in ((), (cseries,), (threads,), (cseries, threads)):
            with self.subTest(compiled=compiled):
                source = "\n".join(cseries_definitions(compiled))
                self.assertEqual(source.count("g_normal_allocation = &normal_allocation"), int(cseries not in compiled))
                self.assertEqual(source.count("int csstricmp("), int(cseries not in compiled))
                for name in ("cseries_initialize", "cseries_dispose"):
                    self.assertEqual(source.count(f"void {name}(void)"), int(cseries not in compiled))
                for name in ("threads_initialize", "threads_dispose"):
                    self.assertEqual(source.count(f"void {name}(void)"), int(threads not in compiled))

    def test_partial_paths_retire_independently(self):
        files = "tag_files/files_windows.cpp"
        cache = "cache/cache_files.cpp"
        for compiled in ((), (files,), (cache,), (files, cache)):
            with self.subTest(compiled=compiled):
                source = "\n".join(path_definitions(compiled))
                self.assertEqual(source.count("void file_path_split("), int(files not in compiled))
                self.assertEqual(source.count("char const *cache_files_map_directory("), int(cache not in compiled))

    def test_exact_enums_and_line_numbers(self):
        for root in (SOURCE, TU_SOURCE):
            with tempfile.TemporaryDirectory() as temp:
                directory = Path(temp)
                includes = enum_headers(directory, ENUMS, root)
                prefix = includes[-1].read_text(encoding="utf-8")
                for name, path in ENUMS:
                    original = (root / path).read_text(encoding="utf-8")
                    start = original.index(f"enum {name}\n")
                    end = original.index("\n};", start) + 3
                    self.assertEqual(prefix.count(original[start:end]), 1)
                    self.assertEqual((directory / path).read_text(encoding="utf-8"),
                                     original[:start] + "\n" * original[start:end].count("\n") + original[end:])

    def test_failed_link_is_never_a_game(self):
        report = dict(configuration="tu15_debug", units={}, link=dict(status="failed", errors=[], unresolved={"missing": {}}))
        with self.assertRaises(SystemExit):
            accept_build(report, False)
        self.assertFalse(accept_build(report, True))
        report["link"]["errors"].append("duplicate")
        with self.assertRaises(SystemExit):
            accept_build(report, True)
        report["link"] = dict(status="linked", errors=[], unresolved={})
        self.assertTrue(accept_build(report, False))
        self.assertFalse(accept_build(report, True))
        report["units"][ENTRY] = {"blocked": {}}
        with self.assertRaises(SystemExit):
            accept_build(report, False)

    def test_september_builds_are_verification_only(self):
        with self.assertRaisesRegex(SystemExit, "TU 1.5 Debug"):
            build_game(False, None, verify_sep27=True)
        for configuration in ("symbols", "profile", "sep27", None):
            report = dict(configuration=configuration, units={}, link=dict(status="linked", errors=[], unresolved={}))
            self.assertFalse(accept_build(report, True))
            with self.assertRaisesRegex(SystemExit, "TU 1.5 Debug"):
                accept_build(report, False)

    def test_inventory_rejects_lost_entry_provider(self):
        report = dict(units={}, link=dict(unresolved={}))
        check_regressions(report)
        report["link"]["unresolved"]["missing"] = dict(callers=[ENTRY], label="shell_initialize()")
        with self.assertRaises(SystemExit):
            check_regressions(report)
        report["link"]["unresolved"].clear()
        report["units"]["cache/physical_memory_map.cpp"] = {"blocked": {}}
        with self.assertRaises(SystemExit):
            check_regressions(report)

    def test_entry_overload_is_a_new_link_failure(self):
        # Keep the name, change the argument list and check the actual x86 symbols.
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for signature, argument in (("void", ""), ("long", "1")):
                code = f"void main_loop({signature}); int main() {{ main_loop({argument}); }}"
                subprocess.run([*compiler(), "-x", "c++", "-c", "-", "-o", "entry.o"],
                               input=code, text=True, cwd=directory, check=True)
                _, required, labels = read_symbols(directory, {"entry.o": ENTRY})
                symbol, = [key for key in required if "main_loop" in key]
                failure = {symbol: dict(label=labels[symbol], callers=[ENTRY])}
                report = dict(units={}, link=dict(unresolved=failure))
                if argument:
                    with self.assertRaises(SystemExit):
                        check_regressions(report)
                else:
                    check_regressions(report)

    def test_regressions_are_by_path_and_exact_symbol(self):
        before = dict(revision="old", compiler="clang", linker="lld", stdlib="stl", flags={}, schema=1,
                      configuration="sep27", target="windows-x86", units={"a": {"blocked": {}}, "b": {}},
                      link=dict(status="failed", errors=[], unresolved={"old", "both"}))
        after = dict(before, units={"a": {}, "b": {"blocked": {}}},
                     link=dict(status="failed", errors=[], unresolved={"both", "new"}))
        after["changes"] = changes(before, after)
        self.assertEqual(after["changes"]["blocked"], dict(new=["b"], resolved=["a"], remaining=[]))
        self.assertEqual(after["changes"]["unresolved"], dict(new=["new"], resolved=["old"], remaining=["both"]))
        with self.assertRaises(SystemExit):
            accept_build(after, True)
        with self.assertRaises(ValueError):
            changes(before, dict(after, flags={"cpp": ["-O0"]}))
        with self.assertRaises(ValueError):
            changes(before, dict(after, configuration="tu15_debug"))
        with self.assertRaises(ValueError):
            changes(before, dict(after, units={"b": {}}))
