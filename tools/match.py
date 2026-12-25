#!/usr/bin/env python3
"""Compile a source file and compare its functions with the original.

  tools/match.py math/integer_math.cpp                     status of every function
  tools/match.py math/integer_math.cpp floor_log2          side-by-side diff of matching names
  tools/match.py scratch/part1.cpp -u math/real_math.cpp
                                                           compare another file with that unit
  tools/match.py -u math/real_math.cpp --asm floor_log2
                                                           only show the original's code

  tools/match.py --inlines math/real_math.h                check the inline functions of a header, each against
                                                           whichever original object has it

-v NAME compares with another version of the game, such as `-v profile`. The file must be inside the repository. Run
bootstrap.py first.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "tools"))

import bootstrap  # noqa: E402
from coff import Coff  # noqa: E402

NOISE = ("??_C@", "__real@", "$", "__ehhandler$", "[")


def cflags_of(library, source):
    return bootstrap.cflags_of(bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json"), library, source)


def build(source, output, cflags, extra=(), unit=None):
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
    cl, _ = bootstrap.compiler()
    folder = bootstrap.folder_of(unit or str(source)) or bootstrap.folder_of(bootstrap.SOURCE_DIR.as_posix() + "/")
    flags = bootstrap.flags_for(config, cflags) + bootstrap.includes_for(folder)
    command = [str(ROOT / cl)] if bootstrap.WINDOWS else [str(ROOT / bootstrap.tool("wibo")), str(ROOT / cl)]
    result = subprocess.run([sys.executable, "tools/cl.py", str(output) + ".d", str(output), str(source), *command,
                             *flags, *extra], capture_output=True, text=True,
                            env={**os.environ, "HALO2_FOLDED": str(bootstrap.SPLIT_DIR / "folded.json"),
                                 "HALO2_FOLDER": folder})
    print(result.stdout + result.stderr, end="")
    return result.returncode == 0


def diff(target, base, out):
    subprocess.run([str(bootstrap.tool("objdiff-cli")), "diff", "-1", str(target), "-2", str(base), "-o", str(out)],
                   check=True, capture_output=True)
    return json.loads(Path(out).read_text())


def rows(symbol):
    for row in symbol.get("instructions", []):
        i = row.get("instruction")
        text = i.get("formatted", "") if i else ""
        yield row.get("diff_kind"), text


def is_initializer(name):
    """objdiff never compares the initializers of run-time initialized variables (_$E21): it reports 0% for them."""
    return re.fullmatch(r"_\$E\d+", name) is not None


def same_text(a, b):
    left, right = [x for _, x in rows(a)], [y for _, y in rows(b)]
    return bool(left) and left == right


def only_names_differ(a, b):
    """Whether the original's unnamed statics (data_XXXXXXXX) are the only difference."""
    left, right = list(rows(a)), list(rows(b))
    if is_initializer(a["name"]):
        left = [("text" if x != y else None, x) for (_, x), (_, y) in zip(left, right)] if len(left) == len(right) else []
        if not left:
            return False
    if len(left) != len(right):
        return False
    for (kind, x), (kind2, y) in zip(left, right):
        # Jump targets are absolute, so their text always differs: objdiff knows whether they are the same.
        if kind not in (None, "DIFF_NONE") or kind2 not in (None, "DIFF_NONE"):
            pattern = re.sub(r"data_[0-9A-F]{8}", r"[^\\s,\\]]+", re.escape(x).replace("data\\_", "data_"))
            if "data_" not in x or not re.fullmatch(pattern, y):
                return False
    return True


def check_inlines(header, names, show_all):
    """`inline` is defined away, so the compiler emits every function of the header."""
    units = json.loads((bootstrap.SPLIT_DIR / "units.json").read_text())
    owner = {n: unit for unit, symbols in units.items() for n, e in symbols.items() if "section" not in e}
    objects = bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json")
    with tempfile.TemporaryDirectory(dir="build") as temp:
        temp = Path(temp)
        source = temp / "inlines.cpp"
        include = header.rsplit("source/", 1)[-1]
        source.write_text(f'#include "cseries/cseries.h"\n#define inline\n#include "{include}"\n')
        # Every unit's copy was built with that unit's flags.
        cflags = {target: cflags_of(library, path) for library in objects.values()
                  for path, target in library["objects"].items()}
        bases = {}
        for name in ("game", "game_size"):
            bases[name] = temp / f"{name}.obj"
            if not build(source, bases[name], name, ["/DCHECK_INLINES"]):
                return 1
        base = bases["game"]
        defined = {s.name for s in Coff(base).symbols if s and s.section > 0 and s.type == 0x20}
        defined = {n for n in defined if not n.startswith(NOISE) and not is_initializer(n)}
        by_unit = {}
        for n in defined & owner.keys():
            by_unit.setdefault(owner[n], set()).add(n)
        matched = total = 0
        for unit, functions in sorted(by_unit.items()):
            report = diff(bootstrap.TARGET_DIR / unit, bases.get(cflags[unit], base), temp / "diff.json")
            right = {s["name"]: s for s in report["right"]["symbols"]}
            for s in report["left"]["symbols"]:
                if s["name"] in functions:
                    total += 1
                    percent = s.get("match_percent", 0)
                    matched += percent == 100
                    if percent != 100:
                        print(f"  {percent:6.2f}%  {s['name']}  ({unit})")
                    if any(w in s["name"] for w in names):
                        show(s, right.get(s["name"]), show_all)
    absent = sorted(defined - owner.keys())
    if absent:
        print("  not in the original: " + ", ".join(absent))
    print(f"{matched} / {total} inline functions match")
    return 0


def show(a, b, show_all):
    print(f"\n=== {a['name']}  {a.get('match_percent', 0):.2f}%")
    for (kind, x), (kind2, y) in zip(rows(a), rows(b)) if b else ():
        changed = kind not in (None, "DIFF_NONE") or kind2 not in (None, "DIFF_NONE")
        if changed or show_all:
            print(f" {'*' if changed else ' '} {x:<62.62} | {y}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", nargs="?", help="source file to compile")
    parser.add_argument("names", nargs="*", help="functions to show (substring of the mangled name)")
    parser.add_argument("-u", "--unit", help="source path of the unit to compare with, if not the file itself")
    parser.add_argument("--asm", action="store_true", help="show the original's code; no source file needed")
    parser.add_argument("--inlines", metavar="HEADER", help="check the inline functions of a header")
    parser.add_argument("-v", "--version", help="version of the game: " +
                        ", ".join(bootstrap.versions()))
    parser.add_argument("-a", "--all", action="store_true", help="show whole functions, not only what differs")
    args = parser.parse_args()
    bootstrap.select(args.version or bootstrap.version_of(args.unit or args.source or args.inlines or ""))
    if args.asm and args.source and args.unit:
        args.names.insert(0, args.source)
        args.source = None

    if args.inlines:
        header = bootstrap.source_path(args.inlines)
        os.chdir(ROOT)
        return check_inlines(header, args.names + ([args.source] if args.source else []), args.all)
    source = bootstrap.source_path(args.source) if args.source else None
    unit = bootstrap.source_path(args.unit) if args.unit else source
    os.chdir(ROOT)
    objects = bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json")
    found = [(lib, lib["objects"][unit]) for lib in objects.values() if unit in lib["objects"]]
    if not found:
        raise SystemExit(f"{unit} is not in objects.json")
    library, target = found[0][0], bootstrap.TARGET_DIR / found[0][1]

    with tempfile.TemporaryDirectory(dir="build") as temp:
        temp = Path(temp)
        if args.asm:
            base = target
        else:
            base = temp / "base.obj"
            if not build(source, base, cflags_of(library, unit), unit=unit):
                return 1
        report = diff(target, base, temp / "diff.json")

    left = {s["name"]: s for s in report["left"]["symbols"]}
    right = {s["name"]: s for s in report["right"]["symbols"]}
    functions = {n: s for n, s in left.items() if s.get("kind") == "SYMBOL_FUNCTION" and s.get("size")}

    if args.names or args.asm:
        shown = [n for n in functions if not args.names or any(w in n for w in args.names)]
        if not shown:
            print("no such function in this unit")
        for name in shown:
            a, b = functions[name], right.get(name, {})
            if args.asm:
                print(f"\n=== {name}")
                for _, text in rows(a):
                    print("   " + text)
            else:
                show(a, b, args.all)
        return 0

    matched = named = 0
    for name, s in functions.items():
        percent = s.get("match_percent", 0) if name in right else None
        if name in right and is_initializer(name) and same_text(s, right[name]):
            percent = 100
        matched += percent == 100
        if percent != 100:
            note = ""
            if percent is not None and only_names_differ(s, right[name]):
                named, note = named + 1, "  (only unnamed statics differ: see tools/name_statics.py)"
            print(f"  {'missing' if percent is None else f'{percent:6.2f}%'}  {s['size']:>5}  {name}{note}")
    extra = [n for n, s in right.items() if s.get("kind") == "SYMBOL_FUNCTION" and s.get("size")
             and n not in left and not n.startswith(NOISE)]
    if extra:
        print("  not in the original object (fine for header inlines): " + ", ".join(extra[:12]))
    data = [(n, s) for n, s in left.items() if s.get("kind") == "SYMBOL_OBJECT" and s.get("size")
            and not n.startswith(NOISE) and s.get("match_percent", 0) != 100]
    if data and not args.unit:
        print("  data that differs: " + ", ".join(f"{n} ({s.get('match_percent', 0):.0f}%)" for n, s in data[:20]))
    print(f"{matched} / {len(functions)} functions match" +
          (f", and {named} more apart from unnamed statics" if named else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
