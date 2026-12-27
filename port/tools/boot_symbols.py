#!/usr/bin/env python3
"""Inventory sep27 x86 object and link gaps without running or distributing game code."""

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from boot_roots import declarations, probe, roots
from check_x86 import compiler, xbox_cpp_flags
from libraries import BUILD
from native_sources import HOST, SOURCE


ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / "config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json"
CONFIGURATION = "sep27"
WINDOWS = sys.platform == "win32"
TARGET = "windows" if WINDOWS else "linux"
ENTRY = "shell/shell_xbox.cpp"


def manifest_units(manifest, source, object_key):
    units = {}
    for group, spec in json.loads(manifest.read_text(encoding="utf-8")).items():
        for name, obj in spec["objects"].items():
            path = (ROOT / name).resolve().relative_to(source).as_posix()
            if path in units:
                raise ValueError(f"Repeated Xbox source {path}")
            units[path] = {"group": group, object_key: obj}
    missing = [path for path in units if not (source / path).is_file()]
    if missing:
        raise ValueError(f"Missing Xbox sources: {missing}")
    return units


def inputs():
    return manifest_units(PROFILE, SOURCE, "profile_object"), HOST


def flags(c=False, extra=()):
    result = [*compiler(), "-x", "c" if c else "c++", "-std=c11" if c else "-std=c++17",
              "-O1", "-msse2", "-fms-extensions", "-fshort-wchar", "-fasm-blocks",
              "-ffunction-sections", "-fdata-sections", "-w", "-ferror-limit=1", "-fno-color-diagnostics",
              "-D_XBOX", *extra, "-I", SOURCE]
    if not WINDOWS:
        # Align Xbox doubles without making Linux's 12-byte long double
        # an invalid array element. These objects never call the host CRT.
        result += ["-malign-double", "-mlong-double-64", "-fno-pic", "-fno-pie"]
    if not c:
        result += xbox_cpp_flags()
    return result


def check_machine(path):
    with path.open("rb") as stream:
        header = stream.read(20)
    if WINDOWS:
        valid = header[:2] == b"\x4c\x01" or (header[:4] == b"\0\0\xff\xff" and header[6:8] == b"\x4c\x01")
    else:
        valid = header[:6] == b"\x7fELF\x01\x01" and header[16:20] == b"\x01\0\x03\0"
    if len(header) < 20 or not valid:
        raise ValueError(f"Expected an i386 object for {path.name}")


def diagnostic(text, source=SOURCE):
    match = re.search(r"^(.+?):(\d+):\d+: (?:fatal )?error: (.+)$", text, re.M)
    if not match or "PLEASE submit a bug report" in text:
        raise RuntimeError(text[:800])
    path, line, message = match.groups()
    path = path.replace("\\", "/")
    prefix = source.as_posix() + "/"
    location = path[len(prefix):] if path.startswith(prefix) else "toolchain/" + path.split("/")[-1]
    missing = re.fullmatch(r"'(.+)' file not found", message)
    reason = message.replace(str(ROOT), ".").replace(ROOT.as_posix(), ".")
    return dict(file=location, line=int(line), reason=reason,
                header=missing[1] if missing else None)


def enum_headers(directory, extra=(), source=SOURCE):
    # game.h includes player_profile.h before multiplayer_game_hopper.h
    # defines the enum stored in the profile. The survey moves only that definition.
    declarations = ['#include "tag_files/string_ids.h"', 'static_assert(sizeof(string_id) == 4);']
    for name, path in [("e_network_game_hopper", "game/multiplayer_game_hopper.h"), *extra]:
        text = (source / path).read_text(encoding="utf-8")
        start = f"enum {name}\n"
        if text.count(start) != 1:
            raise ValueError(f"Review the {name} definition in {path}")
        first = text.index(start)
        enum = text[first:text.index("\n};", first) + 3]
        copy = directory / path
        copy.parent.mkdir(exist_ok=True, parents=True)
        copy.write_text(text.replace(enum, "\n" * enum.count("\n")), encoding="utf-8")
        declarations.extend([enum, f"static_assert(sizeof({name}) == 4);"])
    prefix = directory / ("profile_enums.h" if source == SOURCE else "tu_enums.h")
    prefix.write_text("\n".join(declarations) + "\n", encoding="utf-8")
    return ["-I", directory, "-include", prefix]


def compile_units(directory, units, host):
    retry = [] if WINDOWS else enum_headers(directory)

    # Flat, unique object names make archive members independent of duplicate basenames.
    def compile_one(job):
        index, path = job
        target = directory / f"u{index:04}.o"

        def compile_with(extra):
            return subprocess.run([*flags(path.endswith(".c"), extra), "-c", SOURCE / path, "-o", target],
                                  capture_output=True, text=True, errors="replace")

        result = compile_with([])
        if result.returncode and retry and path.endswith(".cpp"):
            error = diagnostic(result.stderr)
            if error["reason"] in ("field has incomplete type 'string_id'",
                                   "field has incomplete type 'e_network_game_hopper'"):
                units[path]["before_enum_retry"] = error
                result = compile_with(retry)
        if result.returncode:
            units[path]["blocked"] = diagnostic(result.stderr)
            return None
        check_machine(target)
        return target.name, path

    with ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        objects = dict(pair for pair in pool.map(compile_one, enumerate(sorted(units))) if pair)
    if not objects:
        raise RuntimeError("No sep27 objects compiled")
    port = {}
    for i, name in enumerate(host):
        target = directory / f"h{i}.o"
        subprocess.run([*compiler(), "-std=c++17", "-O2", "-msse2", "-I", ROOT / "port/src",
                        "-I", ROOT / "port/include", "-I", BUILD / "source/SDL/include", "-I", BUILD / "source/Vulkan-Headers/include",
                        "-c", ROOT / "port" / name, "-o", target], check=True)
        check_machine(target)
        port[target.name] = "port/" + name
    return objects, port


def read_symbols(directory, files):
    """Use raw names for resolution. The second pass is only for presentation."""
    command = ["llvm-nm", "-A", "-P", "--no-sort", "--extern-only"]

    def scan(*options):
        output = subprocess.check_output([*command, *options, *files], cwd=directory, text=True, errors="replace")
        for line in output.splitlines():
            obj, _, rest = line.partition(": ")
            match = re.fullmatch(r"(.+) (.) [\da-fA-F]+ [\da-fA-F]+", rest)
            if obj not in files or not match:
                raise ValueError(f"Unexpected llvm-nm output: {line}")
            yield files[obj], match[2], match[1]

    defined, required, display = defaultdict(set), defaultdict(set), {}
    pretty = scan("--undefined-only", "--demangle")
    for path, kind, name in scan("--no-demangle"):
        if kind in ("U", "w", "v"):
            other, tag, label = next(pretty)
            if (other, tag) != (path, kind) or display.setdefault(name, label) != label:
                raise ValueError(f"Inconsistent symbol order for {name} in {path}")
            if kind == "U":
                required[name].add(path)
        else:
            defined[name].add(path)
    if next(pretty, None):
        raise ValueError("Extra demangled symbols")
    return defined, required, display


def link_gaps(directory, phase):
    if WINDOWS:
        command = ["lld-link", "/entry:inventory_entry", "/machine:x86", "/subsystem:console",
                   "/nodefaultlib", "/opt:ref", "/demangle:no", "/errorlimit:0", "/out:probe.exe"]
    else:
        command = ["ld.lld", "-m", "elf_i386", "--entry=inventory_entry", "--gc-sections",
                   "--no-demangle", "--error-limit=0", "-o", "probe"]
    result = subprocess.run([*command, phase + ".o", "game.a"], cwd=directory, capture_output=True,
                            text=True, errors="replace")
    gaps = set()
    for line in result.stderr.splitlines():
        if "error:" in line:
            if ": error: undefined symbol: " not in line:
                raise RuntimeError(line)
            gaps.add(line.split(": error: undefined symbol: ", 1)[1])
    if result.returncode not in (0, 1) or bool(result.returncode) != bool(gaps):
        raise RuntimeError(f"Unexpected {phase} link result: {result.stderr[:600]}")
    return gaps


def source_index(units, source=SOURCE):
    # A source spelling suggests where to look. It never satisfies a linker reference.
    definitions = defaultdict(set)
    pattern = re.compile(r"^[\w:*& ]+?[\s*&]((?:\w+::)*\w+)\([^;{}]*?\)\s*(?:const\s*)?\{", re.M)
    for path in units:
        text = (source / path).read_text(encoding="utf-8")
        for match in pattern.finditer(text):
            definitions[match[1]].add(path)
    return definitions


def function_name(label):
    match = re.search(r"((?:\w+::)*\w+)\(", label)
    return match[1] if match else None


def inventory(directory, units, host, objects, port):
    phases, systems, memory = roots()
    prototypes = declarations(SOURCE)
    subprocess.run(["llvm-ar", "rcs", "game.a", *objects], cwd=directory, check=True)
    links = defaultdict(list)
    probes = {}
    for phase, names in phases.items():
        path = directory / (phase + ".cpp")
        path.write_text(probe(names, prototypes), encoding="utf-8")
        obj = path.with_suffix(".o")
        subprocess.run([*flags(), "-c", path, "-o", obj], cwd=directory, check=True)
        check_machine(obj)
        probes[obj.name] = phase
        for symbol in link_gaps(directory, phase):
            links[symbol].append(phase)

    defined, required, display = read_symbols(directory, objects)
    host_defined, _, _ = read_symbols(directory, port)
    _, direct, labels = read_symbols(directory, probes)
    display.update(labels)
    candidates = source_index(units)
    symbols = {}
    for name in sorted(((required.keys() | direct.keys()) - defined.keys()) | links.keys()):
        label = display.get(name, name)
        providers = sorted(candidates.get(function_name(label), []))
        if set(direct.get(name, [])) - set(links.get(name, [])):
            raise ValueError(f"Missing direct linker evidence for {name}")
        if any("blocked" in units[p] for p in providers):
            category = "blocked candidate"
        elif providers or name in defined:
            category = "check signature or linkage"
        elif function_name(label):
            category = "unplaced function"
        else:
            category = "data, runtime or external"
        symbols[name] = dict(label=label, direct=sorted(direct.get(name, [])),
                             links=links.get(name, []), referenced_by=sorted(required.get(name, [])),
                             category=category, source_candidates=providers,
                             host_candidates=sorted(host_defined.get(name, [])))

    summary = {}
    records = {}
    for phase, names in phases.items():
        references = {function_name(display[s]): s for s, stages in direct.items() if phase in stages}
        entries = {}
        for name in names:
            symbol = references.get(name)
            if not symbol:
                if not name.startswith("c_decorator_placement_definition::"):
                    raise ValueError(f"Missing probe reference for {phase}: {name}")
                entries[name] = dict(status="inline")
            else:
                providers = sorted(defined.get(symbol, []))
                entries[name] = dict(status="object" if providers else "unresolved", symbol=symbol, providers=providers)
        records[phase] = entries
        summary[phase] = dict(roots=len(entries), unresolved=sum(r["status"] == "unresolved" for r in entries.values()),
                              linker_names=sum(phase in stages for stages in links.values()))

    entry = "_main" if WINDOWS else "main"
    status = "blocked" if "blocked" in units[ENTRY] else "object" if ENTRY in defined.get(entry, []) else "missing"
    return dict(schema=1, configuration=CONFIGURATION, target=TARGET + "-x86", revision=subprocess.check_output(
                    ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                compiler=subprocess.check_output([*compiler(), "--version"], text=True).splitlines()[0],
                entry=dict(source=ENTRY, symbol=entry, status=status),
                summary=dict(total=len(units), compiled=len(objects), blocked=len(units)-len(objects),
                             enum_retries=sum("before_enum_retry" in u for u in units.values()),
                             recovered=sum("before_enum_retry" in u and "blocked" not in u for u in units.values()),
                             unresolved=len(symbols), linker_names=len(links), phases=summary),
                units=units, host=host, systems=systems, map_memory=memory, roots=records, symbols=symbols)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=BUILD / TARGET / "boot-symbols.json")
    args = parser.parse_args()
    units, host = inputs()
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        objects, port = compile_units(directory, units, host)
        report = inventory(directory, units, host, objects, port)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["summary"], indent=2))
    print("First diagnostics:", Counter(item["blocked"]["header"] or "compiler"
                                      for item in units.values() if "blocked" in item))
    print("Entry:", report["entry"])
    print("Unresolved boot roots:", ", ".join(name for name, item in report["roots"]["boot"].items()
                                              if item["status"] == "unresolved"))
    print("Host name overlaps:", [s["label"] for s in report["symbols"].values() if s["host_candidates"]])
    print(args.out)


if __name__ == "__main__":
    main()
