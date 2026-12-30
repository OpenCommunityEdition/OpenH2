"""Keep local compilation reuse confined to the TU inventory."""

import io
import os
import runpy
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / "tools"))
from native_cache import configure
from native_game import build_game


class NativeCache(unittest.TestCase):
    def test_only_tu_inventory_accepts_cache(self):
        with patch("native_game.make", side_effect=AssertionError("unexpected build")):
            with self.assertRaises(ValueError):
                build_game(False, None, cache_dir=Path("unused"))
            with self.assertRaises(ValueError):
                build_game(True, None, verify_sep27=True, cache_dir=Path("unused"))

        driver = str(PORT / "build.py")
        for target in ("host", "memory", "verify-sep27", "game"):
            with self.subTest(target=target), patch("sys.argv", [driver, target, "--cache-dir", "unused"]), \
                    patch("sys.path", sys.path.copy()), patch("sys.stderr", new_callable=io.StringIO) as errors, \
                    patch("subprocess.run", side_effect=AssertionError("unexpected build")):
                with self.assertRaises(SystemExit) as stopped:
                    runpy.run_path(driver, run_name="__main__")
                self.assertEqual(stopped.exception.code, 2)
                self.assertIn("--cache-dir requires game --report-only", errors.getvalue())

    def test_clean_default_and_missing_tool(self):
        with tempfile.TemporaryDirectory() as temp, patch("native_cache.shutil.which", return_value=None) as which:
            directory = Path(temp)
            self.assertEqual(configure(directory, None, "clang++", False), ([], None))
            which.assert_not_called()
            self.assertEqual(configure(directory, directory / "cache", "clang++", False), ([], None))

    def test_isolate_compiler_and_configuration(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            tools = {name: str(root / name) for name in ("ccache", "clang++")}
            for tool in tools.values():
                Path(tool).touch()

            def setup(name, release=False):
                directory = root / name
                directory.mkdir()
                return configure(directory, root / "cache", "clang++", release)

            with patch("native_cache.shutil.which", side_effect=tools.get), \
                    patch("native_cache.subprocess.check_output", return_value="ccache version 4.14.4\n") as version, \
                    patch.dict(os.environ, CCACHE_REMOTE_STORAGE="unused", CCACHE_CONFIGPATH="unused"):
                prefix, debug = setup("debug")
                self.assertEqual(prefix, [tools["ccache"]])
                self.assertNotIn("CCACHE_REMOTE_STORAGE", debug)
                self.assertEqual(Path(debug["CCACHE_CONFIGPATH"]).parent, root / "debug")
                self.assertEqual(Path(debug["CCACHE_DIR"]).parent, (root / "cache").resolve())
                self.assertEqual(debug["CCACHE_NODIRECT"], "1")
                self.assertEqual(debug["CCACHE_MAXSIZE"], "128MiB")
                _, release = setup("release", True)
                self.assertNotEqual(debug["CCACHE_NAMESPACE"], release["CCACHE_NAMESPACE"])
                Path(tools["clang++"]).write_bytes(b"updated")
                _, changed = setup("changed")
                self.assertNotEqual(debug["CCACHE_COMPILERCHECK"], changed["CCACHE_COMPILERCHECK"])
                tools["clang++"] = tools["ccache"]
                _, alias = setup("alias")
                self.assertEqual(alias["CCACHE_COMPILERCHECK"], "content")
                version.return_value = "ccache version 4.14.3\n"
                self.assertEqual(setup("old"), ([], None))
