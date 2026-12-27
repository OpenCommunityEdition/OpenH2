#!/usr/bin/env python3
"""Compile a source file and compare its functions with the original.

  tools/match.py -v mcc_release math/integer_math.cpp      byte comparison for the partial MCC map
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
    flags = bootstrap.original_folders(config, folder, bootstrap.flags_for(config, cflags) + bootstrap.includes_for(folder))
    command = [str(ROOT / cl)] if bootstrap.WINDOWS else [str(ROOT / bootstrap.tool("wibo")), str(ROOT / cl)]
    script = "tools/cl.py"
    header = bootstrap.header_of(flags)
    if header and "vc80sp1-" in str(cl):
        script = "tools/cl_precompiled.py"  # it makes its own .pch, because the headers may have changed since ninja ran
    elif header and header[0] == "/Yu":
        # Read the precompiled header that ninja made for the unit's files, as build.ninja does (bootstrap.precompiled).
        pch = bootstrap.precompiled_path(Path(unit or source).as_posix(), flags)
        if not Path(pch).exists():
            print(f"{pch} is missing: run `ninja {pch}` first")
            return False
        flags = flags + ["/Fp" + os.path.relpath(pch, f"{folder}build/cl").replace("/", "\\")]
        script = "tools/cl_precompiled.py"
    result = subprocess.run([sys.executable, script, str(output) + ".d", str(output), str(source), *command,
                             *flags, *extra], capture_output=True, text=True,
                            env={**os.environ, "HALO2_FOLDED": str(bootstrap.SPLIT_DIR / "folded.json"),
                                 "HALO2_FOLDER": folder})
    print(result.stdout + result.stderr, end="")
    return result.returncode == 0


def diff(target, base, out, mappings=None):
    cli = bootstrap.tool("objdiff-cli")
    if not mappings:
        subprocess.run([str(cli), "diff", "-1", str(target), "-2", str(base), "-o", str(out)],
                       check=True, capture_output=True)
        return json.loads(Path(out).read_text(encoding="utf-8"))

    # Project mode pairs the mapped definitions. Only the report also applies
    # their mappings to caller scores; keep the raw operands in the disassembly.
    unit = {"name": "check", "target_path": target.resolve().as_posix(), "base_path": base.resolve().as_posix(),
            "symbol_mappings": mappings}
    with tempfile.TemporaryDirectory(dir=out.parent) as folder:
        project = {"build_base": False, "build_target": False, "units": [unit]}
        (Path(folder) / "objdiff.json").write_text(json.dumps(project), encoding="utf-8")
        report = Path(folder) / "report.json"
        subprocess.run([cli, "diff", "-p", folder, "-u", "check", "-o", out], check=True, capture_output=True)
        subprocess.run([cli, "report", "generate", "-p", folder, "-o", report], check=True, capture_output=True)
        scores = {f["name"]: f.get("fuzzy_match_percent", 0)
                  for f in bootstrap.load_json(report)["units"][0].get("functions", ())}
    result = json.loads(out.read_text(encoding="utf-8"))
    for symbol in result["left"]["symbols"]:
        if symbol["name"] in scores:
            symbol["project_percent"] = scores[symbol["name"]]
    return result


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


def score_text(percent, digits=2):
    """Keep the original precision when rounding would hide a difference."""
    rounded = f"{percent:.{digits}f}"
    if 0 < percent < 100 and float(rounded) in (0, 100):
        return f"{percent}%"
    return rounded + "%"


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
                        print(f"  {score_text(percent):>7}  {s['name']}  ({unit})")
                    if any(w in s["name"] for w in names):
                        show(s, right.get(s["name"]), show_all)
    absent = sorted(defined - owner.keys())
    if absent:
        print("  not in the original: " + ", ".join(absent))
    print(f"{matched} / {total} inline functions match")
    return 0


def data_differences(path, unit, mappings=None):
    """What tools/check_data.py says about the variables of one object. objdiff also counts the bytes between variables."""
    import check_data
    from name_statics import Compiled
    compiled = Compiled(path)
    if bootstrap.VERSION == check_data.TU_VERSION:
        xbe = check_data.original_xbe()
        units, addresses = check_data.load_strict_addresses()
        symbols = units[unit]
        found, _, unresolved, partial = check_data.strict_differences(compiled, symbols, addresses, xbe, mappings)
        expected = check_data.selected_data(symbols)
        mappings = mappings or {}
        definitions = {s.name for s in compiled.variables()}
        notes = [f"{name} is missing in ours" for name in sorted(expected) if mappings.get(name, name) not in definitions]
        notes += [f"{name}: {count} unresolved pointer{'s' if count != 1 else ''}" for name, count in unresolved.items()]
        notes += [f"{name}: compared {size} of {declared} expected bytes" for name, (size, declared) in partial.items()]
    else:
        xbe = check_data.load_executable(bootstrap.executable(bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")))
        units, addresses = check_data.load_addresses()
        symbols = units.get(unit) or units.get(re.sub(r"\.obj$", "", unit)) or {}
        found, _ = check_data.differences(compiled, symbols, addresses, xbe, check_data.Layout(units, xbe))
        notes = check_data.unmatched(compiled, symbols)
    return [f"{name} (0x{address:X}) +0x{at:X}: original {original}, ours {ours}"
            for name, address, at, original, ours in found] + notes


def show(a, b, show_all):
    raw = a.get("match_percent", 0)
    score = a.get("project_percent", raw)
    note = f" (raw diff: {score_text(raw)})" if raw != score else ""
    print(f"\n=== {a['name']}  {score_text(score)}{note}")
    if b and a["name"] != b["name"]:
        print(f"    mapped to {b['name']}")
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
                        ", ".join([*bootstrap.versions(), "mcc_release"]))
    parser.add_argument("-a", "--all", action="store_true", help="show whole functions, not only what differs")
    args = parser.parse_args()
    if args.asm and args.source and args.unit:
        args.names.insert(0, args.source)
        args.source = None

    if args.version == "mcc_release":
        import mcc
        os.chdir(ROOT)
        if args.inlines:
            parser.error("MCC does not have a header inventory yet")
        matches, total, _ = mcc.compare(args.source, args.unit, args.names, args.asm, args.all)
        return int(not args.asm and matches != total)
    bootstrap.select(args.version or bootstrap.version_of(args.unit or args.source or args.inlines or ""))
    if args.inlines:
        header = bootstrap.source_path(args.inlines)
        os.chdir(ROOT)
        return check_inlines(header, args.names + ([args.source] if args.source else []), args.all)
    source = bootstrap.source_path(args.source) if args.source else None
    unit = bootstrap.source_path(args.unit) if args.unit else source
    os.chdir(ROOT)
    objects = bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json")
    found = [(name, lib) for name, lib in objects.items() if unit in lib["objects"]]
    if not found:
        raise SystemExit(f"{unit} is not in objects.json")
    library_name, library = found[0]
    target_name = library["objects"][unit]
    target = bootstrap.TARGET_DIR / target_name
    mappings = {} if args.asm else bootstrap.load_json(bootstrap.CONFIG_DIR / "symbol_mappings.json").get(
        bootstrap.unit_name(library_name, unit), {})

    with tempfile.TemporaryDirectory(dir="build") as temp:
        temp = Path(temp)
        if args.asm:
            base = target
        else:
            base = temp / "base.obj"
            if not build(source, base, cflags_of(library, unit), unit=unit):
                return 1
        report = diff(target, base, temp / "diff.json", mappings)
        wrong_data = [] if args.asm or args.names or args.unit else data_differences(base, target_name, mappings)

    left = {s["name"]: s for s in report["left"]["symbols"]}
    right = {s["name"]: s for s in report["right"]["symbols"]}
    functions = {n: s for n, s in left.items() if s.get("kind") == "SYMBOL_FUNCTION" and s.get("size")}

    if args.names or args.asm:
        shown = [n for n in functions if not args.names or any(w in n or w in mappings.get(n, "") for w in args.names)]
        if not shown:
            print("no such function in this unit")
        for name in shown:
            a, b = functions[name], right.get(mappings.get(name, name))
            if args.asm:
                print(f"\n=== {name}")
                for _, text in rows(a):
                    print("   " + text)
            else:
                show(a, b, args.all)
        return 0

    matched = named = 0
    for name, s in functions.items():
        other = right.get(mappings.get(name, name))
        percent = s.get("project_percent", s.get("match_percent", 0)) if other else None
        if other and is_initializer(name) and same_text(s, other):
            percent = 100
        matched += percent == 100
        if percent != 100:
            note = ""
            if other and only_names_differ(s, other):
                named, note = named + 1, "  (only unnamed statics differ: see tools/name_statics.py)"
            score = "missing" if percent is None else score_text(percent)
            print(f"  {score:>7}  {s['size']:>5}  {name}{note}")
    paired = {mappings.get(n, n) for n in left}
    extra = [n for n, s in right.items() if s.get("kind") == "SYMBOL_FUNCTION" and s.get("size")
             and n not in paired and not n.startswith(NOISE)]
    if extra:
        print("  not in the original object (fine for header inlines): " + ", ".join(extra[:12]))
    for text in wrong_data[:20]:
        print("  data that differs: " + text)
    print(f"{matched} / {len(functions)} functions match" +
          (f", and {named} more apart from unnamed statics" if named else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
