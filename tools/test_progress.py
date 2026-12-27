"""Local progress must include every original and never count a stale object."""

import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import match
import progress


class ScoreTest(unittest.TestCase):
    def test_only_an_exact_match_displays_as_complete(self):
        self.assertEqual(match.score_text(100), "100.00%")
        self.assertEqual(match.score_text(99.99502), "99.99502%")
        self.assertEqual(match.score_text(99.7, 0), "99.7%")
        self.assertEqual(match.score_text(0.001), "0.001%")
        self.assertEqual(match.score_text(0), "0.00%")
        self.assertEqual(match.score_text(85.4321), "85.43%")

    def test_mapped_diff_keeps_raw_operands_and_real_project_scores(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            target, base = root / "left.obj", root / "right.obj"
            mappings = {"original": "ours"}
            raw = {"left": {"symbols": [{"name": "original", "match_percent": 57},
                                        {"name": "caller", "match_percent": 98}]},
                   "right": {"symbols": [{"name": "ours"}, {"name": "caller"}]}}
            scores = [{"name": "original", "fuzzy_match_percent": 57},
                      {"name": "caller", "fuzzy_match_percent": 100}]

            def run(command, **kwargs):
                folder = Path(command[command.index("-p") + 1])
                project = json.loads((folder / "objdiff.json").read_text(encoding="utf-8"))
                self.assertFalse(project["build_base"] or project["build_target"])
                unit, = project["units"]
                self.assertEqual(unit["symbol_mappings"], mappings)
                self.assertEqual(Path(unit["base_path"]), base.resolve())
                self.assertEqual(Path(unit["target_path"]), target.resolve())
                result = raw if command[1] == "diff" else {"units": [{"functions": scores}]}
                Path(command[command.index("-o") + 1]).write_text(json.dumps(result), encoding="utf-8")

            with patch("match.subprocess.run", side_effect=run):
                result = match.diff(target, base, root / "diff.json", mappings)
            changed, caller = result["left"]["symbols"]
            self.assertEqual(changed["project_percent"], 57)
            self.assertEqual(caller["project_percent"], 100)
            with patch("sys.stdout", new_callable=io.StringIO) as out:
                match.show(changed, result["right"]["symbols"][0], False)
                match.show(caller, result["right"]["symbols"][1], False)
            self.assertIn("mapped to ours", out.getvalue())
            self.assertIn("100.00% (raw diff: 98.00%)", out.getvalue())
            self.assertEqual(list(root.iterdir()), [root / "diff.json"])


class BuiltProjectTest(unittest.TestCase):
    def test_missing_stale_and_unimplemented_units(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            units = []
            for name in ("current", "missing", "stale", "unimplemented"):
                unit = {"name": name, "target_path": f"target/{name}.obj",
                        "metadata": {"source_path": f"versions/test/source/{name}.cpp"}}
                if name != "unimplemented":
                    unit["base_path"] = f"{name}.obj"
                if name in ("current", "stale"):
                    (folder / unit["base_path"]).touch()
                units.append(unit)
            units[0]["symbol_mappings"] = {"original": "recovered"}
            original = json.dumps({"units": units, "build_base": True, "build_target": False})
            plan = "CL  versions/test/source/precompiled.h\nCL test versions\\test\\source\\stale.cpp\n"
            result = progress.built_project(folder, "test", plan, json.loads(original))
            self.assertFalse(result["build_base"] or result["build_target"])
            self.assertEqual([u["target_path"] for u in result["units"]], ["../" + u["target_path"] for u in units])
            self.assertEqual([u.get("base_path") for u in result["units"]], ["../current.obj", None, None, None])
            self.assertEqual(result["units"][0]["symbol_mappings"], units[0]["symbol_mappings"])
            for plan in ("CL test unknown.cpp", "CL other versions/test/source/current.cpp", "unexpected"):
                with self.subTest(plan=plan), self.assertRaises(SystemExit):
                    progress.built_project(folder, "test", plan, json.loads(original))

    def test_clean_build(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            unit = {"name": "game", "base_path": "game.obj", "target_path": "target/game.obj",
                    "metadata": {"source_path": "versions/test/source/game.cpp"}}
            (folder / "game.obj").touch()
            result = progress.built_project(folder, "test", "ninja: no work to do.\n", {"units": [unit]})
            self.assertEqual(result["units"][0]["base_path"], "../game.obj")

    def test_verify_requires_built_tu(self):
        with patch("sys.argv", ["progress.py", "report.json", "--verify"]), \
                patch("sys.stderr", new_callable=io.StringIO) as err, self.assertRaises(SystemExit):
            progress.main()
        self.assertIn("--verify requires --built VERSION", err.getvalue())

        for version in ("tool07", "sep27"):
            with self.subTest(version=version):
                result = subprocess.run([sys.executable, "-B", "tools/progress.py", "--built", version, "--verify"],
                                        cwd=progress.ROOT, capture_output=True, text=True)
                self.assertEqual(result.returncode, 1)
                self.assertEqual(result.stderr.strip(), "--verify is only supported for tu15_debug")


class ReadmeTest(unittest.TestCase):
    def test_in_progress_rows_and_complete_title_grouping(self):
        results = []
        for name, title, matched in (
            ("tu15_debug", "02.09.27.09809_TU1.5, Mar 20 2007, halo2debug.xbe (TU 1.5 Debug, reconstructed map)", 1),
            ("win", "02.09.15.09656, Sep 15 2004, tool.exe (Windows)", 2),
            ("profile", '02.09.15.09656, Sep 15 2004, "profile" configuration (optimized)', 2),
            ("symbols", '02.09.15.09656, Sep 15 2004, "symbols" configuration (unoptimized)', 2),
        ):
            total = progress.Total()
            total.add({"total_code": 2, "matched_code": matched, "total_functions": 2, "matched_functions": matched})
            config = {"name": name, "title": title}
            if name == "tu15_debug":
                config["reconstructed_map"] = True
            results.append((config, total, {}))
        text, complete = progress.markdown(results)

        self.assertEqual(complete, 3)
        self.assertIn("| **tu15_debug** | `halo2debug.xbe`, Mar 20 2007 |", text)
        self.assertIn("| Windows | `win` | 2 |", text)
        self.assertIn("| Xbox | `profile` `symbols` | 4 |", text)
        completed_tu, _ = progress.markdown([(results[0][0], results[1][1], {})])
        self.assertIn("[`02.09.27.09809_TU1.5`](versions/02.09.27.09809_TU1.5/source) | Xbox | `tu15_debug` | 2 identified |",
                      completed_tu)

        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "README.md"
            path.write_text(f"badge/Programs_matched-2%20of%203-green\n{progress.START}\nold\n{progress.END}\n",
                            encoding="utf-8")
            with patch("sys.stdout", new_callable=io.StringIO):
                progress.update_readme(path, text, f"{complete}%20of%20{len(results)}")
            self.assertEqual(path.read_text(encoding="utf-8"),
                             f"badge/Programs_matched-3%20of%204-green\n{progress.START}\n{text}\n{progress.END}\n")


if __name__ == "__main__":
    unittest.main()
