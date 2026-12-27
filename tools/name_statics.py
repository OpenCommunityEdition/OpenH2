#!/usr/bin/env python3
"""Work out the names of static variables and constants from functions that already match.

The linker map leaves statics out, so the original refers to them as data_XXXXXXXX. When a compiled function has
the same instructions as the original one, its references tell what each of them is called. This adds the names to
config/<build>/symbols.txt.

  tools/name_statics.py                              every source file that is built
  tools/name_statics.py math/color_math.cpp          only this one
  tools/name_statics.py -u math/real_math.cpp build/scratch/part1.cpp
  tools/name_statics.py --inlines math/real_math.h
  tools/name_statics.py -v profile --built

Run bootstrap.py afterwards to split again with the new names.
"""

import argparse
import collections
import json
import os
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]

import bootstrap  # noqa: E402
import match  # noqa: E402
from coff import Coff  # noqa: E402
from split import load_extra_symbols  # noqa: E402
from xbe import load as load_executable  # noqa: E402

COMPILER_NAMES = re.compile(r"\$|__real@|\?\?_C@|_\$|__ehhandler|\[|\.")
FUNCTION = 0x20
COMDAT = 0x1000


class Compiled:
    def __init__(self, path):
        self.coff = Coff(path)
        self.by_section = collections.defaultdict(list)
        for s in self.coff.symbols:
            if s and s.section > 0 and s.storage in (2, 3) and not s.name.startswith((".", "$L")):
                self.by_section[s.section].append(s)
        for symbols in self.by_section.values():
            symbols.sort(key=lambda s: s.value)

    def functions(self):
        for symbols in self.by_section.values():
            for s in symbols:
                if s.type == FUNCTION:
                    yield s

    def variables(self):
        for symbols in self.by_section.values():
            for s in symbols:
                if s.type != FUNCTION and s.storage in (2, 3) and not s.name.startswith((".", "$")):
                    yield s

    def end(self, symbol):
        later = [s.value for s in self.by_section[symbol.section] if s.value > symbol.value]
        section = self.coff.sections[symbol.section - 1]
        return min(later, default=max(section.size, len(section.data)))

    def code(self, symbol, size=0):
        """The bytes without the fields of its relocations, and those. `size` is that of the original function: padding after it, from
        the linker or from the compiler, is left out."""
        section = self.coff.sections[symbol.section - 1]
        code = bytearray(section.data[symbol.value:self.end(symbol)])
        if size and not code[size:].strip(b"\xcc\x90"):
            del code[size:]
        relocations = {}
        for offset, index, _ in section.relocations:
            at = offset - symbol.value
            if 0 <= at <= len(code) - 4:
                relocations[at] = (self.coff.symbols[index], int.from_bytes(code[at:at + 4], "little", signed=True))
                code[at:at + 4] = bytes(4)
        return bytes(code), relocations

    def owner(self, symbol, addend):
        """The variable a reference lands in; compilers refer to statics as section + offset too."""
        if symbol.section <= 0 or not symbol.name.startswith("."):
            return symbol, addend
        at = symbol.value + addend
        inside = [s for s in self.by_section[symbol.section] if s.value <= at]
        return (inside[-1], at - inside[-1].value) if inside else (symbol, addend)


def same_value(compiled, symbol, size, xbe, address):
    """Instructions do not show which of two constants is used, but their values do."""
    section = compiled.coff.sections[symbol.section - 1]
    pointers = {r[0] + i for r in section.relocations for i in range(4)}
    ours = section.data[symbol.value:symbol.value + size].ljust(size, b"\0")
    original = xbe.read(address, size)
    return all(a == b for i, (a, b) in enumerate(zip(ours, original)) if symbol.value + i not in pointers)


def by_place(compiled, unit, units, xbe, named):
    """{address: (name, object, size)} of the variables that stand between known ones: the linker keeps the order of a section. `named`
    are the addresses with a name."""
    found = {}
    symbols = units[unit]
    addresses = {name: entry["address"] for name, entry in symbols.items()}
    for number, variables in compiled.by_section.items():
        section = compiled.coff.sections[number - 1]
        if section.flags & COMDAT or not section.name.startswith((".data", ".rdata")):
            continue
        variables = [v for v in variables if v.type != FUNCTION and not COMPILER_NAMES.match(v.name)]
        for i, symbol in enumerate(variables):
            if symbol.name in addresses:
                continue
            size = compiled.end(symbol) - symbol.value
            around = [next((addresses[v.name] - v.value for v in side if v.name in addresses), None)
                      for side in (variables[i::-1], variables[i:])]
            # One neighbour is enough when the contents are unmistakable, or not zero and right beside it.
            contents = len(section.data[symbol.value:symbol.value + size].replace(b"\0", b"")) + \
                4 * sum(symbol.value <= r[0] < symbol.value + size for r in section.relocations)
            beside = any(v.name in addresses for v in variables[max(i - 1, 0):i + 2])
            distinct = contents >= 4 or contents >= 2 and beside
            for shift in dict.fromkeys(a for a in around if a is not None and (around[0] == around[1] or distinct)):
                address = symbol.value + shift
                place = xbe.section_at(address)
                if place and not place.executable and named.get(address, "data_").startswith("data_") and \
                        not any(address < a < address + size and not n.startswith("data_") for a, n in named.items()) and \
                        same_value(compiled, symbol, size, xbe, address) and pointers_fit(compiled, symbol, size, xbe, address):
                    found[address] = (symbol.name, unit.split("/")[1], size)
                    break
    return found


def pointers_fit(compiled, symbol, size, xbe, address):
    """Whether the original has a pointer wherever our variable has one, and the same text behind those to strings."""
    section = compiled.coff.sections[symbol.section - 1]
    for offset, index, _ in section.relocations:
        if symbol.value <= offset < symbol.value + size:
            value = int.from_bytes(xbe.read(address + offset - symbol.value, 4), "little")
            target = compiled.coff.symbols[index]
            if not value or xbe.section_at(value) is None:
                return False
            if target.name.startswith("??_C@") and target.section > 0:
                text = bytes(compiled.coff.sections[target.section - 1].data[target.value:compiled.end(target)])
                if xbe.read(value, len(text)) != text:
                    return False
    return True


def find(compiled, unit, model, units, xbe, known):
    """{address: (name, object, size)} for what `compiled` tells about `unit`."""
    found = {}
    for symbol in [*compiled.functions(), *compiled.variables()]:
        entry = units[unit].get(symbol.name)
        if entry is None or (symbol.type == FUNCTION) == ("section" in entry):
            continue
        code, relocations = compiled.code(symbol, entry["size"] if symbol.type == FUNCTION else 0)
        if symbol.type != FUNCTION:
            # The size from the map runs up to the next named symbol, so it can be too large.
            size = compiled.end(symbol) - symbol.value
            code = code or bytes(size)  # .bss
            if entry["size"] < size:
                continue
            if entry["size"] > size and entry["address"] not in known:
                found[entry["address"]] = (symbol.name, unit.split("/")[1], size)
        original = bytearray(xbe.read(entry["address"], entry["size"]))[:len(code)]
        if len(original) != len(code) or symbol.type == FUNCTION and entry["size"] != len(code):
            continue
        values = {at: int.from_bytes(original[at:at + 4], "little") for at in relocations}
        for at in relocations:
            original[at:at + 4] = bytes(4)
        if bytes(original) != code:
            continue
        for at, (symbol, addend) in relocations.items():
            target = values[at]
            section = xbe.section_at(target)
            if not model["names"].get(target, "data_").startswith("data_") or section is None or \
                    section.name not in (".rdata", ".data"):
                continue
            symbol, addend = compiled.owner(symbol, addend)
            if symbol.type == FUNCTION or COMPILER_NAMES.match(symbol.name):
                continue
            address = target - addend
            if symbol.section <= 0:
                continue  # defined in another file
            size = compiled.end(symbol) - symbol.value
            named = model["names"].get(address, "data_")
            if not named.startswith("data_") and named != symbol.name:
                print(f"  {address:#x}: {symbol.name} contradicts {named}")
                continue
            # The gap to the next COFF symbol can include alignment after an array.
            if address in known:
                name, owner, extent = known[address]
                if extent and name == symbol.name and owner in (unit, unit.split("/")[1]):
                    size = min(size, extent)
            if not same_value(compiled, symbol, size, xbe, address):
                print(f"  {address:#x}: not {symbol.name}, because its value differs")
                continue
            if known.get(address, (symbol.name,))[0] != symbol.name or address in found and \
                    found[address][0] != symbol.name:
                print(f"  {address:#x}: {symbol.name} contradicts {known.get(address, found.get(address))[0]}")
                continue
            if address not in known:
                found[address] = (symbol.name, unit.split("/")[1], size)
    for address, value in by_place(compiled, unit, units, xbe, model["names"]).items():
        if address not in known and value[0] not in {name for name, *_ in found.values()}:
            found.setdefault(address, value)
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sources", nargs="*")
    parser.add_argument("--inlines", metavar="HEADER", help="learn from the inline functions of a header")
    parser.add_argument("-u", "--unit", help="source path of the unit the given files are parts of")
    parser.add_argument("-v", "--version", help="version of the game: " + ", ".join(bootstrap.versions()))
    parser.add_argument("-b", "--built", action="store_true", help="use the objects ninja built, which is faster")
    parser.add_argument("-n", "--dry-run", action="store_true")
    args = parser.parse_args()
    os.chdir(ROOT)

    if args.version:
        bootstrap.select(args.version)
    args.unit = args.unit and bootstrap.source_path(args.unit)
    args.sources = [bootstrap.source_path(s) for s in args.sources]
    xbe = load_executable(bootstrap.executable(bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")))
    raw = json.loads((bootstrap.SPLIT_DIR / "delink.json").read_text())
    model = {"names": {n["addr"]: n["name"] for n in raw["names"]}}
    units = json.loads((bootstrap.SPLIT_DIR / "units.json").read_text())
    path = bootstrap.CONFIG_DIR / "symbols.txt"
    known = load_extra_symbols(path)
    objects = bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json")
    owner = {s: (lib, t) for lib in objects.values() for s, t in lib["objects"].items()}

    found = {}
    with tempfile.TemporaryDirectory(dir="build") as temp:
        output = Path(temp) / "base.obj"
        if args.inlines:
            source = Path(temp) / "inlines.cpp"
            source.write_text('#include "cseries/cseries.h"\n#define inline\n'
                              f'#include "{args.inlines.rsplit("source/", 1)[-1]}"\n')
            if not match.build(source, output, "game", ["/DCHECK_INLINES"]):
                return 1
            compiled = Compiled(output)
            for unit in units:
                found |= find(compiled, unit, model, units, xbe, known)
        else:
            for source in args.sources or [s for s in owner if Path(s).exists()]:
                library, unit = owner[args.unit or source]
                built = (bootstrap.OBJECT_DIR / source).with_suffix(".obj")
                if args.built:
                    if built.exists():
                        found |= find(Compiled(built), unit, model, units, xbe, known)
                    continue
                if match.build(source, output, match.cflags_of(library, args.unit or source), unit=args.unit or source):
                    found |= find(Compiled(output), unit, model, units, xbe, known)

    # A variable has one address: what is listed already stays, and a name found at several addresses is no use.
    listed = {(m[1], m[2]) for m in re.finditer(r"(?m)^(\S+) = 0x[0-9A-Fa-f]+ (\S+)", path.read_text(encoding="utf-8"))}
    times = collections.Counter((name, obj) for name, obj, _ in found.values())
    found = {a: v for a, v in found.items() if (v[0], v[1]) not in listed and times[v[0], v[1]] == 1}

    by_object = collections.defaultdict(list)
    starts = sorted({*model["names"], *found, *known} - {0})
    for address, (name, obj, size) in sorted(found.items()):
        # Alignment can make our object's gap to the next variable larger than the original's.
        following = next((a for a in starts if a > address and not model["names"].get(a, "").startswith("data_")
                          or a > address and a in found), address + size)
        size = min(size, following - address)
        by_object[obj].append(f"{name} = 0x{address:08X} {obj} size:0x{size:X}")
    for lines in by_object.values():
        print("\n".join("  " + line for line in lines))
    print(f"{len(found)} new names")
    if found and not args.dry_run:
        text = path.read_text(encoding="utf-8").rstrip("\n") + "\n"
        for obj, lines in sorted(by_object.items()):
            text += f"\n# {obj}\n" + "\n".join(lines) + "\n"
        path.write_text(text, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
