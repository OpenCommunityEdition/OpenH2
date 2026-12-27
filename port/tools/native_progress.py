"""Print the README compilation tables from a pair of TU Debug CI reports."""

import argparse
import json
import sys
from pathlib import Path

from native_game import blocked_paths, tu_inputs


def compiled(report, target, units):
    if report["configuration"] != "tu15_debug" or report["target"] != target:
        raise ValueError(f"Expected a TU 1.5 Debug {target} report")
    if report["units"].keys() != units.keys() or any(
            "replacement" in report["units"][path] or
            report["units"][path].get("tu_object") != unit["tu_object"] or
            report["units"][path].get("group") != unit.get("group") for path, unit in units.items()):
        raise ValueError("Expected the current TU Debug manifest")

    paths = [path for path in report["objects"].values() if path in units]
    blocked = blocked_paths(report)
    if len(set(paths)) != len(paths) or set(paths) != units.keys() - blocked:
        raise ValueError("Every TU unit must have one full object or a blocking diagnostic")
    return set(paths)


def bar(count, total):
    filled = count * 20 // total
    return "`" + "█" * filled + "░" * (20 - filled) + "`"


def tables(windows, linux):
    if not windows["revision"] or windows["revision"] != linux["revision"]:
        raise ValueError("Use both CI jobs from the same revision")
    units, _ = tu_inputs()
    targets = {"Windows": compiled(windows, "windows-x86", units),
               "Linux": compiled(linux, "linux-x86", units)}
    total = len(units)
    print("| Target | Source files compiled | % | Files | Blocked |")
    print("| --- | --- | ---: | ---: | ---: |")
    for name, paths in targets.items():
        count = len(paths)
        print(f"| {name} x86 | {bar(count, total)} | {count / total:.2%} | {count} / {total} | {total - count} |")

    print("\n<details>\n<summary>Progress by source folder</summary>\n")
    print("| Folder | Windows x86 | Files | Linux x86 | Files |")
    print("| --- | --- | ---: | --- | ---: |")
    folders = {}
    for path in units:
        folder = path.split("/", 1)[0] if "/" in path else "."
        folders.setdefault(folder, set()).add(path)
    for name, files in sorted(folders.items()):
        row = [f"`{name}`"]
        for paths in targets.values():
            count = len(files & paths)
            row.extend([bar(count, len(files)), f"{count} / {len(files)}"])
        print("| " + " | ".join(row) + " |")
    print("\n</details>")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("windows", type=Path)
    parser.add_argument("linux", type=Path)
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    tables(json.loads(args.windows.read_text(encoding="utf-8")), json.loads(args.linux.read_text(encoding="utf-8")))
