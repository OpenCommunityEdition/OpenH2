#!/usr/bin/env python3
"""Summarize the objdiff reports of all versions: print them, or with --readme write them into README.md.

`ninja progress` and `ninja readme` run this.
"""

import argparse
import collections
import json
import re
from pathlib import Path

START = "<!-- progress: written by `ninja readme`, do not edit -->"
END = "<!-- /progress -->"
BAR = 20
ROOT = Path(__file__).resolve().parent.parent


class Total:
    def __init__(self):
        self.code = self.matched_code = self.functions = self.matched_functions = self.files = self.matched_files = 0

    def add(self, measures):
        get = lambda key: int(measures.get(key, 0))
        self.code += get("total_code")
        self.matched_code += get("matched_code")
        self.functions += get("total_functions")
        self.matched_functions += get("matched_functions")
        self.files += 1
        # A file with nothing but tables counts by its data.
        what = "functions" if get("total_functions") else "data"
        self.matched_files += get(f"total_{what}") > 0 and get(f"matched_{what}") == get(f"total_{what}")

    @property
    def percent(self):
        return 100 * self.matched_code / self.code if self.code else 0.0


def percent_text(total, digits=2):
    """Rounded down, so that 100% means all of it, and never 0 when something matches."""
    if not total.code:
        return "no code"
    scale = 10 ** digits
    value = 100 * scale * total.matched_code // total.code / scale
    return f"<{1 / scale:.{digits}f}%" if total.matched_code and not value else f"{value:.{digits}f}%"


def bar(total):
    filled = BAR * total.matched_code // total.code if total.code else 0
    return "█" * filled + "░" * (BAR - filled)


def collect(report):
    overall, folders = Total(), collections.defaultdict(Total)
    for unit in report["units"]:
        overall.add(unit["measures"])
        folders[unit["metadata"]["source_path"].split("source/", 1)[1].split("/")[0]].add(unit["measures"])
    return overall, dict(sorted(folders.items()))


def title(report):
    """What the version of this report is called: its folder in build/ has the name of the one in config/."""
    text = (ROOT / "config" / report.parent.name / "config.json").read_text(encoding="utf-8")
    return json.loads(re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE))["title"]


def markdown(name, overall, folders):
    lines = [
        f"### {name}",
        "",
        f"**{percent_text(overall, 3)}** of the code matches: {overall.matched_functions:,} of {overall.functions:,} "
        f"functions, {overall.matched_files:,} of {overall.files:,} files complete.",
        "",
        f"`{bar(overall)}`",
        "",
        "<details>",
        "<summary>Progress by source folder</summary>",
        "",
        "| Folder | Code matched | | Functions | Files complete |",
        "|---|---|--:|--:|--:|",
    ]
    for name, t in folders.items():
        lines.append(f"| `{name}` | `{bar(t)}` | {percent_text(t)} | {t.matched_functions:,} / {t.functions:,} "
                     f"| {t.matched_files:,} / {t.files:,} |")
    return "\n".join(lines + ["", "</details>"])


def update_readme(path, text, percent):
    readme = path.read_text(encoding="utf-8")
    if readme.count(START) != 1 or readme.count(END) != 1:
        raise SystemExit(f"{path}: expected one `{START}` and one `{END}`")
    before, rest = readme.split(START)
    after = rest.split(END)[1]
    updated = f"{before}{START}\n{text}\n{END}{after}"
    updated = re.sub(r"(badge/Matched-)[^-]*-", lambda m: f"{m[1]}{percent.replace('%', '%25')}-", updated)
    if updated != readme:
        path.write_text(updated, encoding="utf-8", newline="\n")
        print(f"Updated {path}")
    else:
        print(f"{path} is up to date")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reports", type=Path, nargs="+")
    parser.add_argument("--readme", type=Path, help="write the summary into this file instead of printing it")
    args = parser.parse_args()
    results = [(title(path), *collect(json.loads(path.read_text(encoding="utf-8")))) for path in args.reports]
    if args.readme:
        update_readme(args.readme, "\n\n".join(markdown(*r) for r in results), percent_text(results[0][1]))
        return
    for name, overall, folders in results:
        print(name)
        for name, t in [*folders.items(), ("total", overall)]:
            print(f"{name:<14} {t.matched_functions:>6} / {t.functions:<6} functions   {percent_text(t, 3):>8} of code   "
                  f"{t.matched_files:>3} / {t.files} files")


if __name__ == "__main__":
    main()
