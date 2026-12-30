"""Exercise the local coverage and branch checks without contacting a remote."""

import sys
import unittest
from pathlib import Path
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_pr import BUILDS, REPO, cleanup, matching, remote_tips


HEAD = "a" * 40
BASE = "b" * 40
MERGE = "c" * 40
REF = "refs/heads/example"


class Checkout(unittest.TestCase):
    def test_complete_named_reports(self):
        reports = [f"{title}\ntotal   {n} / {n} functions 100.000% of code {m} / {m} files\n"
                   for title, (_, n, m) in BUILDS.items()]
        output = "".join(reports)
        self.assertEqual(set(matching(output)), {"symbols", "profile", "sep27", "tu15_debug"})
        for invalid in (output + reports[0], "".join(reports[1:]), output.replace("100.000", "99.999"),
                        output.replace("800 /", "799 /"), output.replace("26951 /", "26950 /")):
            with self.assertRaises(ValueError):
                matching(invalid)

    def test_remote_requires_both_tips_before_merge(self):
        url = f"https://github.com/{REPO}.git"
        main = MERGE + "\trefs/heads/main"
        tip = HEAD + "\t" + REF
        with patch("verify_pr.git") as git:
            git.side_effect = [url, url, main]
            self.assertFalse(remote_tips(MERGE, "example", HEAD, allow_missing=True))
            for result in (main, tip, main + "\n" + tip.replace(HEAD, BASE), main.replace(MERGE, BASE) + "\n" + tip):
                git.side_effect = [url, url, result]
                with self.assertRaises(ValueError):
                    remote_tips(MERGE, "example", HEAD)
            git.side_effect = [url, "wrong"]
            with self.assertRaises(ValueError):
                remote_tips(MERGE, "example", HEAD)

    def test_cleanup_guards_and_exact_deletions(self):
        pr = dict(number=1, state="closed", merged=True, merge_commit_sha=MERGE)
        merge = [" ".join([MERGE, BASE, HEAD]), "tree", "tree"]
        local = ["main", MERGE, "", REF + " " + HEAD]
        push = call("push", "--no-follow-tags", "--no-recurse-submodules",
                    "--force-with-lease=" + REF + ":" + HEAD, "origin", ":" + REF)
        delete = call("update-ref", "--no-deref", "-d", REF, HEAD)
        with patch("verify_pr.remote_tips", side_effect=[True, False]), patch("verify_pr.git") as git:
            git.side_effect = merge + local + [""] + local + [""]
            cleanup(pr, "example", BASE, HEAD, MERGE)
            self.assertIn(push, git.call_args_list)
            self.assertEqual(git.call_args, delete)

        for index, value in ((0, " ".join([MERGE, HEAD, BASE])), (1, "other"), (4, BASE), (5, "dirty"),
                             (6, REF + " " + BASE), (6, REF + "/nested " + HEAD),
                             (6, REF + " " + HEAD + " another-worktree")):
            with self.subTest(index=index), patch("verify_pr.git") as git:
                answers = merge + local
                answers[index] = value
                git.side_effect = answers
                with self.assertRaises(ValueError):
                    cleanup(pr, "example", BASE, HEAD, MERGE)
                self.assertNotIn(push, git.call_args_list)
                self.assertNotIn(delete, git.call_args_list)
