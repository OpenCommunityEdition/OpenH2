import itertools
import json
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

from comparison_cases import (CASES, MATCHMAKING_VERSIONS, audio, matchmaking, physics,
                              rendering, simulation, write_cases)

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
from compare import run
from compare_media import measure


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.results = itertools.count()

    def check(self, left, right):
        paths = self.root / "a.json", self.root / "b.json"
        for path, data in zip(paths, (left, right)):
            path.write_text(json.dumps(data), encoding="utf-8")
        out = self.root / str(next(self.results))
        return run(*paths, out)

    def test_all_five_commands(self):
        fixtures = self.root / "fixtures"
        write_cases(fixtures)
        expected = {
            "rendering": (31, "targets.color"),
            "audio": (14, "samples"),
            "physics": (9, "contacts.count"),
            "matchmaking": (1, "skill_level"),
            "simulation": (1, "random_seed"),
        }
        self.assertEqual(set(CASES), set(expected))
        for tool, (tick, field) in expected.items():
            with self.subTest(tool=tool):
                reports = []
                for i, (name, code) in enumerate((("same", 0), ("same", 0), ("changed", 1), ("missing", 2))):
                    out = self.root / f"{tool}-{i}"
                    cmd = [sys.executable, "-B", TOOLS / "compare.py", fixtures / f"{tool}-reference.json",
                           fixtures / f"{tool}-{name}.json", "--out", out]
                    proc = subprocess.run(cmd, text=True, capture_output=True)
                    self.assertEqual(proc.returncode, code, proc.stdout + proc.stderr)
                    result = json.loads((out / "report.json").read_text(encoding="utf-8"))
                    status = ("pass", "different", "blocked")[code]
                    self.assertEqual(result["status"], status)
                    self.assertIn(status.upper(), proc.stdout)
                    if code == 1:
                        print("Expected difference", proc.stdout.split(" (")[0].strip())
                    reports.append(result)
                self.assertEqual(reports[0], reports[1])
                diff = reports[2]["difference"]
                self.assertEqual((diff["tick"], diff["field"]), (tick, field))
                if tool == "rendering":
                    self.assertEqual(diff["bounds"], [1, 1, 4, 2])
                    self.assertEqual(diff["changed_pixels"], 8)
                    png = (self.root / "rendering-2" / diff["image"]).read_bytes()
                    self.assertEqual(struct.unpack_from(">II", png, 16), (6, 4))
                    self.assertEqual(zlib.decompress(png[41:]).count(255), 8 * 3)
                elif tool == "audio":
                    self.assertEqual((diff["channel"], diff["sample_range"]), ("left", [1, 3]))
                elif tool == "matchmaking":
                    self.assertEqual((diff["expected"], diff["actual"]), (19, 20))

    def test_bad_evidence_cannot_pass(self):
        for tool, build in CASES.items():
            with self.subTest(tool=tool):
                reference, candidate = build(False), build(False)
                candidate["records"][0]["inputs"]["extra"] = True
                self.assertEqual(self.check(reference, candidate)["status"], "blocked")
                candidate = build(False)
                candidate["records"].append(candidate["records"][0])
                self.assertEqual(self.check(reference, candidate)["status"], "blocked")
                candidate["records"] = []
                self.assertEqual(self.check(candidate, candidate)["status"], "blocked")

    def test_blank_capture_identifiers_block_even_identical_traces(self):
        for build, path in (
            (rendering, ("records", 0, "camera")),
            (audio, ("records", 0, "inputs", "event")),
            (audio, ("settings", "channels", 0)),
            (matchmaking, ("settings", "network_configuration")),
            (matchmaking, ("settings", "hopper_configuration")),
        ):
            with self.subTest(path=path):
                trace = build(False)
                value = trace
                for key in path[:-1]:
                    value = value[key]
                value[path[-1]] = " \t"
                self.assertEqual(self.check(trace, trace)["status"], "blocked")
        for build, field in ((rendering, "targets"), (physics, "bodies"), (simulation, "objects")):
            with self.subTest(field=field):
                trace = build(False)
                entries = trace["records"][0][field]
                entries[" "] = entries.pop(next(iter(entries)))
                self.assertEqual(self.check(trace, trace)["status"], "blocked")

    def test_reports_are_isolated(self):
        trace = self.root / "trace.json"
        out = self.root / "report"
        trace.write_text('{"schema": 1, "schema": 2}', encoding="utf-8")
        self.assertIn("duplicate field", run(trace, trace, out)["reason"])
        with self.assertRaises(FileExistsError):
            run(trace, trace, out)
        self.assertEqual(json.loads((out / "report.json").read_text())["status"], "blocked")

    def test_only_aligned_evidence_can_be_compared(self):
        left, right = audio(False), audio(False)
        right["settings"]["sample_rate"] = 44100
        self.assertEqual(self.check(left, right)["status"], "blocked")
        left, right = rendering(False), rendering(True)
        del right["records"][0]["draw_state"]
        self.assertEqual(self.check(left, right)["status"], "blocked")
        left, right = simulation(False), simulation(True)
        del right["records"][-1]
        self.assertEqual(self.check(left, right)["status"], "blocked")

    def test_frame_alignment_and_alpha(self):
        left, right = rendering(False), rendering(False)
        right["records"].reverse()
        self.assertEqual(self.check(left, right)["status"], "pass")
        frame = right["records"][0]
        frame["presented"] = dict(frame["presented"])
        image = frame["presented"]
        image["rgba"] = image["rgba"][:-2] + "ff"
        diff = self.check(left, right)["difference"]
        self.assertEqual((diff["field"], diff["bounds"]), ("presented", [5, 3, 5, 3]))
        frame["draw_state"][0]["blend"] = True
        self.assertEqual(self.check(left, right)["difference"]["field"], "draw_state[0].blend")
        frame["camera"] = "player_1"
        self.assertEqual(self.check(left, right)["status"], "blocked")
        del left["records"][0]["targets"]["color"]["rgba"]
        self.assertEqual(self.check(left, left)["status"], "blocked")

    def test_event_alignment_preserves_arrival_and_tail(self):
        left, right = audio(False), audio(False)
        r = right["records"][0]
        r["samples"].insert(0, [0, 0])
        r["event_sample"] += 1
        report = self.check(left, right)
        self.assertEqual(report["status"], "pass")
        metrics = report["measurements"][0]["reference"]["left"]
        self.assertEqual((metrics["arrival_sample"], metrics["peak"], metrics["decay_60db_samples"]), (1, 8000, 3))
        r["samples"][-1][1] = 1
        self.assertEqual(self.check(left, right)["difference"]["sample_range"], [5, 5])
        r["samples"].pop()
        self.assertEqual(self.check(left, right)["status"], "blocked")
        self.assertEqual(measure([0, 4, 0, -4] * 3, 8000)["pitch_hz"], 2000)

    def test_contacts_callbacks_and_transforms(self):
        left, right = physics(False), physics(False)
        body = right["records"][1]["bodies"]["box"]
        body["transform"][9] = 3
        self.assertEqual(self.check(left, right)["difference"]["field"], "bodies.box.transform[9]")
        right["records"][0]["callbacks"].reverse()
        self.assertEqual(self.check(left, right)["difference"]["field"], "callbacks[0]")
        body["linear_velocity"][1] = float("nan")
        self.assertEqual(self.check(left, right)["status"], "blocked")

    def test_stable_body_ids_and_ray_casts(self):
        left, right = physics(False), physics(False)
        a, b = left["records"][0], right["records"][0]
        second = dict(a["bodies"]["box"], active=False)
        a["bodies"]["second"] = second
        b["bodies"] = {"second": second, **b["bodies"]}
        self.assertEqual(self.check(left, right)["status"], "pass")
        b["ray_casts"][0]["hit"] = "second"
        self.assertEqual(self.check(left, right)["difference"]["field"], "ray_casts[0].hit")

    def test_matchmaking_rule_versions(self):
        left = matchmaking(False)
        for key, version in zip(("network_configuration", "hopper_configuration"), MATCHMAKING_VERSIONS):
            self.assertEqual(left["settings"][key], version)
            other = matchmaking(False)
            other["settings"][key] = "old"
            self.assertEqual(self.check(left, other)["status"], "blocked")

    def test_candidate_order_and_team_assignment(self):
        left, right = matchmaking(False), matchmaking(False)
        r = right["records"][0]
        r["teams"].reverse()
        self.assertEqual(self.check(left, right)["difference"]["field"], "teams[0][0]")
        r["inputs"]["candidates"].reverse()
        self.assertEqual(self.check(left, right)["status"], "blocked")

    def test_named_simulation_state(self):
        left, right = simulation(False), simulation(False)
        record = right["records"][1]
        record["objects"]["5"].update(host_address=123, padding=[0, 1])
        self.assertEqual(self.check(left, right)["status"], "pass")
        record["checkpoint"]["restored"] = True
        self.assertEqual(self.check(left, right)["difference"]["field"], "checkpoint.restored")
        right["seed"] += 1
        self.assertEqual(self.check(left, right)["status"], "blocked")
