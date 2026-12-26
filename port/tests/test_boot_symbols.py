"""Guard the inventory against false resolution, omitted callbacks and stale object lists."""

import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from boot_roots import roots
from boot_symbols import ENTRY, SOURCE, check_machine, diagnostic, enum_headers, flags, inputs, link_gaps, read_symbols


class BootSymbols(unittest.TestCase):
    def test_profile_and_host_are_separate(self):
        units, host = inputs()
        self.assertEqual(Counter(unit["group"] for unit in units.values()), {
            "blamlib": 501, "executable": 5, "graphicslib": 80, "libtiff": 19,
            "networkinglib": 133, "objectslib": 36, "zlib": 14,
        })
        self.assertEqual(units[ENTRY]["group"], "executable")
        self.assertEqual(units["shell/xbox/shell_xbox.cpp"]["group"], "blamlib")
        self.assertIn("memory/rockall_heap.cpp", units)
        self.assertTrue(all(p.startswith("src/") for p in host))

    def test_indirect_calls(self):
        phases, systems, memory = roots()
        self.assertEqual((len(systems), len(memory)), (68, 8))
        for _, start, stop, *callbacks in systems:
            self.assertIn(start, phases["boot"])
            self.assertIn(stop, phases["shutdown"])
            self.assertTrue(set(callbacks) - {"NULL"} <= set(phases["map"]))
        self.assertIn("game_sound_initialize", phases["boot"])
        self.assertIn("havok_initialize", phases["boot"])
        self.assertIn("c_beam::dispose", phases["shutdown"])
        self.assertIn("network_memory_shared_initialize", phases["map"])
        self.assertIn("online_initialize", phases["network"])

    def test_first_error(self):
        text = (f"{SOURCE}/input/input_xbox.cpp:6:10: fatal error: 'xtl.h' file not found\n"
                "other.cpp:1:1: error: later\n")
        failure = diagnostic(text)
        self.assertEqual((failure["file"], failure["line"], failure["header"]),
                         ("input/input_xbox.cpp", 6, "xtl.h"))
        with self.assertRaises(RuntimeError):
            diagnostic("clang: error: unknown argument")

    def test_enum_retry_preserves_the_definition(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            enum_headers(directory)
            header = Path("game/multiplayer_game_hopper.h")
            original = (SOURCE / header).read_text(encoding="utf-8")
            generated = (directory / header).read_text(encoding="utf-8")
            prefix = (directory / "profile_enums.h").read_text()
            start = original.index("enum e_network_game_hopper\n")
            end = original.index("\n};", start) + 3
            self.assertIn(original[start:end], prefix)
            self.assertEqual(generated, original[:start] + "\n" * original[start:end].count("\n") + original[end:])

    def test_linker_requires_exact_signature(self):
        # The wrong overload and a provider in the host must not satisfy a game reference.
        code = {
            "boot": 'void needed(long); extern "C" void inventory_entry() { needed(1); }',
            "wrong": "void needed(int) {}",
            "right": "void needed(long) {}",
        }
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for name, text in code.items():
                (directory / f"{name}.cpp").write_text(text)
                subprocess.run([*flags(), "-c", f"{name}.cpp", "-o", f"{name}.o"], cwd=directory, check=True)
                check_machine(directory / f"{name}.o")
            _, required, _ = read_symbols(directory, {"boot.o": "boot"})
            wrong, _, _ = read_symbols(directory, {"wrong.o": "wrong"})
            right, _, _ = read_symbols(directory, {"right.o": "right"})
            self.assertFalse(required.keys() & wrong.keys())
            symbol, = required.keys() & right.keys()
            subprocess.run(["llvm-ar", "rcs", "game.a", "wrong.o"], cwd=directory, check=True)
            self.assertIn(symbol, link_gaps(directory, "boot"))
            subprocess.run(["llvm-ar", "rcs", "game.a", "right.o"], cwd=directory, check=True)
            self.assertNotIn(symbol, link_gaps(directory, "boot"))
