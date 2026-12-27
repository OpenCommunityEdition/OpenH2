#!/usr/bin/env python3
"""Inventory the pinned retail Havok candidate in a local Git repository without checking it out."""

import argparse
import csv
import io
import json
import posixpath
import re
import subprocess
from collections import Counter, defaultdict
from pathlib import Path


REVISION = "75c48a9959e816cf8410e22a317778d2ecd3c321"
HAVOK = "third:havok"
STARTUP = "port/library/startup.c"


def inventory(functions, ranges):
    owners = {}
    for row in functions:
        address = int(row["va"], 16)
        if address in owners:
            raise ValueError(f"duplicate address {row['va']}")
        owners[address] = row["owner"]

    selected = set()
    for rule in ranges:
        low, high = int(rule["start"], 16), int(rule["end"], 16)
        within = {address for address in owners if low <= address < high}
        if rule["owner"] == HAVOK:
            selected.update(within)
        else:
            selected.difference_update(within)
    if selected != {address for address in owners if owners[address] == HAVOK}:
        raise ValueError("owner ranges and Havok rows disagree")

    files = defaultdict(set)
    calls = []
    status = Counter()
    for row in functions:
        owner = row["owner"]
        files[row["source"]].add(owner)
        if owner == HAVOK:
            status[row["status"]] += 1
        for target in row["calls"].split():
            callee = owners.get(int(target, 16), "unknown")
            if (owner == HAVOK) != (callee == HAVOK):
                calls.append(dict(caller=row["va"], target=target, caller_owner=owner, target_owner=callee))
    return files, status, calls


def trace_history(files, history):
    # Follow exact renames such as the mass move at dd413661b. Keep the old
    # paths visible so reviewers can check splits and edits across branches.
    names = {path: path for path in files}
    for line in history.splitlines():
        if line.startswith("@"):
            commit = line[1:]
        elif line:
            change, *paths = line.split("\t")
            path = names.get(paths[-1])
            if path:
                files[path]["commits"].append(commit)
                if change == "R100":
                    names[paths[0]] = path
                    files[path]["previous_paths"].append(paths[0])


def review(repository):
    def git(*args):
        return subprocess.check_output(["git", "--no-replace-objects", "-C", repository, *args],
                                       text=True, encoding="utf-8")

    if git("rev-parse", "--is-shallow-repository").strip() != "false":
        raise ValueError("use full Git history for the file review")
    rows = list(csv.DictReader(io.StringIO(git("show", REVISION + ":config/functions.csv"))))
    rules = json.loads(git("show", REVISION + ":config/owners.json"))
    owners, status, calls = inventory(rows, rules["ranges"])
    sources = [path for path, group in owners.items() if HAVOK in group]

    # Include implementation files as well as headers. Some units include a .cpp directly.
    scope = ["src", "include", STARTUP]
    blobs = {}
    for line in git("ls-tree", "-r", REVISION, "--", *scope).splitlines():
        metadata, path = line.split("\t")
        blobs[path] = metadata.split()[2]
    includes = defaultdict(set)
    external = defaultdict(set)
    native = defaultdict(list)
    pattern = r'^[[:space:]]*#[[:space:]]*include|GAME_BUILD'
    for line in git("grep", "-nE", pattern, REVISION, "--", *scope).splitlines():
        _, path, number, text = line.split(":", 3)
        if "GAME_BUILD" in text:
            native[path].append(int(number))
        match = re.match(r'\s*#\s*include\s*["<]([^">]+)', text)
        if match:
            name = match[1]
            local = posixpath.normpath(posixpath.join(posixpath.dirname(path), name))
            if local in blobs:
                includes[path].add(local)
            elif "include/" + name in blobs:
                includes[path].add("include/" + name)
            else:
                external[path].add(name)

    pending = [*sources, STARTUP]
    files = {}
    while pending:
        path = pending.pop()
        if path in files:
            continue
        files[path] = dict(blob=blobs[path], owners=sorted(owners[path]), includes=sorted(includes[path]),
                           external=sorted(external[path]), game_build_lines=native[path],
                           commits=[], previous_paths=[])
        pending.extend(includes[path])

    history = git("log", "--topo-order", "--no-merges", "-M100%", "--format=@%H", "--name-status",
                  REVISION, "--", *scope)
    trace_history(files, history)

    return dict(revision=REVISION, status=status, sources=len(sources), files=files, boundary_calls=calls)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path)
    try:
        print(json.dumps(review(parser.parse_args().repository), indent=2, sort_keys=True))
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Havok review failed. {error}\n")
