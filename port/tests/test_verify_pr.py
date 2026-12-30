"""Check PR evidence with synthetic reviews and hosted job results."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_pr import verify_checks


HEAD = "a" * 40
BASE = "b" * 40


def evidence():
    names = [f"{platform} {task}" for platform in ("Windows", "Linux")
             for task in ("x86", "host and September", "TU")]
    jobs = [dict(id=10 + i, run_id=1, run_attempt=1, head_sha=HEAD, name=name,
                 status="completed", conclusion="success") for i, name in enumerate(names)]
    return dict(self_review=HEAD, independent_review=HEAD, reviews=[],
                review=dict(headRefOid=HEAD, baseRefOid=BASE, reviewDecision=None,
                            reviewThreads=dict(pageInfo=dict(hasNextPage=False), nodes=[])),
                run=dict(id=1, run_attempt=1, head_sha=HEAD, path=".github/workflows/port.yml",
                         event="pull_request", status="completed", conclusion="success",
                         name="Native port", head_branch="workflow-verification"),
                jobs=dict(total_count=len(jobs), jobs=jobs))


class VerifyChecks(unittest.TestCase):
    def test_complete_evidence_in_any_job_order(self):
        data = evidence()
        verify_checks(data, HEAD, BASE)
        data["jobs"]["jobs"].reverse()
        data["review"].update(reviewDecision="APPROVED")
        data["review"]["reviewThreads"]["nodes"].append(dict(isResolved=True))
        verify_checks(data, HEAD, BASE)

    def test_reviews_must_cover_the_current_revision(self):
        for change in (dict(self_review=BASE), dict(independent_review=BASE),
                       dict(reviews=[dict(state="CHANGES_REQUESTED")])):
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify_checks(dict(evidence(), **change), HEAD, BASE)
        for change in (dict(headRefOid=BASE), dict(baseRefOid=HEAD),
                       dict(reviewDecision="CHANGES_REQUESTED"), dict(reviewDecision="REVIEW_REQUIRED")):
            data = evidence()
            data["review"].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)

    def test_unresolved_or_incomplete_threads(self):
        for change in (dict(nodes=[dict(isResolved=False)]), dict(pageInfo=dict(hasNextPage=True))):
            data = evidence()
            data["review"]["reviewThreads"].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)

    def test_wrong_or_unfinished_workflow(self):
        for change in (dict(head_sha=BASE), dict(event="push"), dict(path=".github/workflows/other.yml"),
                       dict(name="Other"), dict(status="in_progress"), dict(conclusion="failure")):
            data = evidence()
            data["run"].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)

    def test_each_workload_and_gate_is_required(self):
        for index in range(6):
            data = evidence()
            missing = data["jobs"]["jobs"].pop(index)
            data["jobs"]["total_count"] -= 1
            with self.subTest(missing=missing["name"]), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)

    def test_incomplete_page_and_duplicate_jobs(self):
        data = evidence()
        data["jobs"]["total_count"] += 1
        with self.assertRaises(ValueError):
            verify_checks(data, HEAD, BASE)
        for key in ("name", "id"):
            data = evidence()
            jobs = data["jobs"]["jobs"]
            jobs[0][key] = jobs[1][key]
            with self.subTest(duplicate=key), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)

    def test_jobs_must_succeed_in_the_same_run_and_attempt(self):
        for change in (dict(run_id=2), dict(run_attempt=2), dict(head_sha=BASE),
                       dict(status="queued", conclusion=None), dict(status="in_progress"),
                       dict(conclusion="failure"), dict(conclusion="cancelled"), dict(conclusion="skipped")):
            data = evidence()
            data["jobs"]["jobs"][-1].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify_checks(data, HEAD, BASE)
