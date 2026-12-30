"""Measure elapsed time and runner use separately for the split x86 jobs."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from workflow_times import measure


RUN = dict(id=7, head_sha="a" * 40, run_attempt=1, path=".github/workflows/port.yml",
           event="pull_request", status="completed", conclusion="success", created_at="2026-01-01T00:00:00Z")


def attempt(number=1, offset=0):
    # The Linux gate finishes while Windows is still compiling.
    times = [("Windows x86", 15, 18), ("Linux TU", 6, 9), ("Windows TU", 4, 14),
             ("Linux host and September", 5, 10), ("Linux x86", 10, 11), ("Windows host and September", 2, 12)]
    jobs = [dict(name=name, id=10 * number + i, run_id=RUN["id"], run_attempt=number, head_sha=RUN["head_sha"],
                 status="completed", conclusion="success", started_at=f"2026-01-01T00:00:{start + offset:02}Z",
                 completed_at=f"2026-01-01T00:00:{end + offset:02}Z")
            for i, (name, start, end) in enumerate(times)]
    return dict(total_count=len(jobs), jobs=jobs)


class WorkflowTimes(unittest.TestCase):
    def test_overlapping_jobs_and_queue_delay(self):
        page = attempt()
        page["jobs"][0]["completed_at"] = "2026-01-01T01:00:18+01:00"
        self.assertEqual(measure(RUN, [page]), dict(
            elapsed=18, runner=32, attempts=[32],
            Windows=dict(span=16, runner=23, queue=2), Linux=dict(span=6, runner=9, queue=5)))

    def test_retry_includes_earlier_work_and_wait(self):
        first = attempt()
        first["jobs"][0]["conclusion"] = "failure"
        first["jobs"][2].update(conclusion="cancelled", completed_at="2026-01-01T00:00:07Z")
        self.assertEqual(measure(dict(RUN, run_attempt=2), [first, attempt(2, 30)]), dict(
            elapsed=48, runner=57, attempts=[25, 32],
            Windows=dict(span=46, runner=39, queue=2), Linux=dict(span=36, runner=18, queue=5)))

    def test_requires_the_complete_pr_run(self):
        for change in (dict(path="other.yml"), dict(event="push"), dict(status="in_progress"),
                       dict(conclusion="failure"), dict(run_attempt=2)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                measure(dict(RUN, **change), [attempt()])
        for pages in ([attempt(), attempt(2, 15)], [attempt(2, 30), attempt()]):
            with self.assertRaises(ValueError):
                measure(dict(RUN, run_attempt=2), pages)

    def test_rejects_incomplete_or_duplicate_jobs(self):
        page = attempt()
        for count, jobs in ((7, page["jobs"]), (5, page["jobs"][1:])):
            with self.assertRaises(ValueError):
                measure(RUN, [dict(total_count=count, jobs=jobs)])
        for field in ("name", "id"):
            page = attempt()
            page["jobs"][0][field] = page["jobs"][1][field]
            with self.subTest(field=field), self.assertRaises(ValueError):
                measure(RUN, [page])

    def test_final_jobs_must_succeed_on_the_same_revision_and_attempt(self):
        for change in (dict(run_id=8), dict(run_attempt=2), dict(head_sha="b" * 40), dict(status="queued"),
                       dict(conclusion="failure"), dict(conclusion="cancelled"), dict(conclusion="skipped")):
            page = attempt()
            page["jobs"][1].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                measure(RUN, [page])

    def test_invalid_times_and_premature_gate(self):
        for index, start in ((1, "2026-01-01T00:00:06"), (1, "2025-12-31T23:59:59Z"),
                             (1, "2026-01-01T00:00:10Z"), (0, "2026-01-01T00:00:13Z")):
            page = attempt()
            page["jobs"][index]["started_at"] = start
            with self.subTest(start=start), self.assertRaises(ValueError):
                measure(RUN, [page])
