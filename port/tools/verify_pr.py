"""Check a reviewed OpenH2 PR or remove its verified branch after a merge."""

import argparse
import json
import re
import subprocess
import sys


REPO = "OpenCommunityEdition/OpenH2"
JOBS = {f"{os} {task}" for os in ("Windows", "Linux") for task in ("host and September", "TU", "x86")}
BUILDS = {
    '02.09.15.09656, Sep 15 2004, "symbols" configuration (unoptimized, with asserts)': ("symbols", 26951, 800),
    '02.09.15.09656, Sep 15 2004, "profile" configuration (optimized)': ("profile", 19288, 787),
    '02.09.27.09809, Sep 27 2004, "profile" configuration (optimized)': ("sep27", 19368, 788),
    "02.09.27.09809_TU1.5, Mar 20 2007, halo2debug.xbe (TU 1.5 Debug, reconstructed map)": ("tu15_debug", 26662, 810),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def matching(output):
    totals = {}
    pending = None
    for line in output.splitlines():
        if line in BUILDS:
            require(pending is None, "Missing Xbox total")
            pending = BUILDS[line]
        elif line.startswith("total "):
            require(pending is not None, "Unexpected Xbox total")
            name, functions, files = pending
            expected = f"total {functions} / {functions} functions 100.000% of code {files} / {files} files"
            require(name not in totals and " ".join(line.split()) == expected, "Check Xbox coverage for " + name)
            totals[name] = dict(functions=functions, files=files)
            pending = None
    require(not pending and len(totals) == len(BUILDS), "Incomplete Xbox configurations")
    return totals


def verify_checks(data, head, base):
    review = data["review"]
    threads = review["reviewThreads"]
    require(data["self_review"] == data["independent_review"] == head, "Review the final head")
    require(review["headRefOid"] == head and review["baseRefOid"] == base, "Stale reviews")
    require(review["reviewDecision"] in (None, "APPROVED") and len(data["reviews"]) < 100 and
            all(item["state"] in ("COMMENTED", "APPROVED", "DISMISSED") for item in data["reviews"]),
            "Check hosted reviews")
    require(threads["pageInfo"]["hasNextPage"] is False and
            all(thread["isResolved"] is True for thread in threads["nodes"]), "Check review threads")

    run = data["run"]
    require(run["path"] == ".github/workflows/port.yml" and run["event"] == "pull_request" and
            run["name"] == "Native port" and run["head_sha"] == head and
            run["status"] == "completed" and run["conclusion"] == "success", "Check the PR run")
    jobs = data["jobs"]["jobs"]
    require(data["jobs"]["total_count"] == len(jobs) == len(JOBS) == len({j["id"] for j in jobs}) and
            {j["name"] for j in jobs} == JOBS, "Missing or duplicate jobs")
    for job in jobs:
        require(job["run_id"] == run["id"] and job["run_attempt"] == run["run_attempt"] and
                job["head_sha"] == head and job["status"] == "completed" and job["conclusion"] == "success",
                "Check job " + job["name"])


def git(*args):
    return subprocess.check_output(["git", "--no-replace-objects", *args], text=True).strip()


def checkout(branch, revision):
    require(git("branch", "--show-current") == branch and git("rev-parse", "HEAD") == revision and
            not git("status", "--porcelain", "--untracked-files=normal"), "Checkout changed")


def remote_tips(main, branch, head, *, allow_missing=False):
    for extra in ([], ["--push"]):
        urls = git("remote", "get-url", "--all", *extra, "origin")
        require(urls in (f"https://github.com/{REPO}.git", f"git@github.com:{REPO}.git"), "Check origin")
    ref = "refs/heads/" + branch
    lines = git("ls-remote", "--refs", "origin", "refs/heads/main", ref).splitlines()
    expected = {main + "\trefs/heads/main"}
    if not allow_missing or len(lines) > 1:
        expected.add(head + "\t" + ref)
    require(len(lines) == len(expected) and set(lines) == expected, "Remote branch moved")
    return len(lines) == 2


def check(data, branch, base, head):
    pr = data["pr"]
    run = data["run"]
    require(pr["state"] == "open" and pr["draft"] is False and pr["mergeable"] is True and
            pr["mergeable_state"] == "clean", "Check PR protections")
    require(run["head_branch"] == branch and any(p["number"] == pr["number"] and
            p["head"]["sha"] == head and p["base"]["sha"] == base for p in run["pull_requests"]),
            "Run belongs to another PR or base")
    verify_checks(data, head, base)
    checkout(branch, head)
    require(git("rev-parse", "refs/heads/main") == base and git("merge-base", base, head) == base, "Check main")
    totals = matching(subprocess.check_output(["ninja", "progress", "-j", "6"], text=True))
    remote_tips(base, branch, head)
    checkout(branch, head)
    return dict(number=pr["number"], base=base, head=head, xbox=totals, run=run["id"],
                attempt=run["run_attempt"], jobs={job["name"]: job["id"] for job in data["jobs"]["jobs"]})


def cleanup(pr, branch, base, head, merge):
    require(pr["state"] == "closed" and pr["merged"] is True and pr["merge_commit_sha"] == merge,
            "Expected the confirmed merge")
    require(git("rev-list", "--parents", "-n", "1", merge).split() == [merge, base, head] and
            git("rev-parse", merge + "^{tree}") == git("rev-parse", head + "^{tree}"), "Unexpected merge")
    ref = "refs/heads/" + branch

    def check_local():
        checkout("main", merge)
        # A symbolic ref or a branch checked out in another worktree has extra output.
        fields = "--format=%(refname) %(objectname) %(symref) %(worktreepath)"
        require(git("for-each-ref", fields, ref) == ref + " " + head,
                "Check the local feature branch")

    check_local()
    if remote_tips(merge, branch, head, allow_missing=True):
        git("push", "--no-follow-tags", "--no-recurse-submodules",
            "--force-with-lease=" + ref + ":" + head, "origin", ":" + ref)
    require(not remote_tips(merge, branch, head, allow_missing=True), "Remote branch still present")
    check_local()
    git("update-ref", "--no-deref", "-d", ref, head)
    return dict(number=pr["number"], merge=merge, removed=branch, head=head)


def verify(args, data):
    pr = data["pr"]
    require(pr["number"] == args.number and pr["base"]["repo"]["full_name"] == REPO and
            pr["head"]["repo"]["full_name"] == REPO and pr["base"]["ref"] == "main" and
            pr["head"]["ref"] == args.branch and args.branch.lower() != "main" and
            pr["head"]["sha"] == args.head and pr["base"]["sha"] == args.base, "Check PR identity")
    require(git("check-ref-format", "--branch", args.branch) == args.branch, "Check feature branch")
    for sha in (args.head, args.base, args.cleanup):
        if sha is not None:
            require(re.fullmatch("[0-9a-f]{40}", sha), "Use full commit IDs")
    if args.cleanup:
        return cleanup(pr, args.branch, args.base, args.head, args.cleanup)
    return check(data, args.branch, args.base, args.head)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("number", type=int)
    parser.add_argument("branch")
    parser.add_argument("base")
    parser.add_argument("head")
    parser.add_argument("--cleanup", metavar="MERGE", help="remove the merged feature branch with explicit permission")
    try:
        print(json.dumps(verify(parser.parse_args(), json.load(sys.stdin)), sort_keys=True))
    except (KeyError, TypeError, ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"PR check stopped. {error}\n")
