#!/usr/bin/env python3
"""Compare the tag definitions of the Windows programs with the original executable.

  tools/check_tag_definitions.py -v tool04                          every compiled object
  tools/check_tag_definitions.py -v tool04 scenario/scenario.cpp    only the groups of this file

The maps of these programs name no data, so tools/check_data.py has nothing to compare there. This one finds the tag groups in the original
by their name and signature and follows every pointer from there: blocks, versions of their fields, enumerations, strings and functions.
Build the version first. Functions that the linker folded are only reported with -f."""
import argparse
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import bootstrap  # noqa: E402
from check_data import load_addresses, plain  # noqa: E402
from name_statics import FUNCTION, Compiled  # noqa: E402
from xbe import load as load_executable  # noqa: E402

GROUP = re.compile(r"_group@@3Utag_group@@A$")


class Comparison:
    def __init__(self, objects, executable, addresses):
        self.objects = objects
        self.executable = executable
        self.names = {}
        for units in addresses.values():
            for name, entry in units.items():
                self.names.setdefault(entry["address"], set()).add(name)
        self.externals = {}
        for path, compiled in objects.items():
            for s in compiled.coff.symbols:
                if s and s.section > 0 and s.storage == 2 and s.type != FUNCTION:
                    self.externals.setdefault(s.name, (path, s))
        self.seen, self.found, self.functions = {}, [], []

    def read(self, address, size):
        try:
            data = self.executable.read(address, size)
        except (ValueError, IndexError, StopIteration, AttributeError):
            return None
        return bytes(data) if data is not None and len(data) == size else None

    def text(self, address):
        section = self.executable.section_at(address)
        return (self.read(address, min(4096, section.end - address)) or b"").split(b"\0")[0] if section else b""

    def groups(self, name, signature):
        """The addresses of the group: a pointer to its name, its flags, its signature"""
        found = []
        contents = [(s.va, self.read(s.va, min(s.raw_size, s.end - s.va)) or b"") for s in self.executable.sections]
        for start, data in contents:
            at = data.find(name + b"\0")
            while at >= 0:
                wanted = struct.pack("<I", start + at) + signature
                for other, words in contents:
                    i = words.find(wanted)
                    while i >= 0:
                        found.append(other + i)
                        i = words.find(wanted, i + 1)
                at = data.find(name + b"\0", at + 1)
        return found

    def compare(self, path, symbol, address, origin):
        """Compares a variable of ours with the original's at `address`, then everything it points to."""
        work = [(path, symbol, address, origin)]
        while work:
            path, symbol, address, origin = work.pop()
            if symbol.section <= 0:
                if symbol.type == FUNCTION or symbol.name not in self.externals:
                    self.functions.append((symbol.name, address, origin))
                    continue
                path, symbol = self.externals[symbol.name]
            if symbol.type == FUNCTION:
                self.functions.append((symbol.name, address, origin))
                continue
            key = path, symbol.section, symbol.value
            if key in self.seen:
                # equal strings of several objects have one address or many
                if self.seen[key] != address and not symbol.name.startswith("??_C@"):
                    self.found.append((origin, symbol.name, f"at 0x{self.seen[key]:X} and 0x{address:X}"))
                continue
            self.seen[key] = address
            compiled = self.objects[path]
            section = compiled.coff.sections[symbol.section - 1]
            size = compiled.end(symbol) - symbol.value
            ours = bytes(section.data[symbol.value:symbol.value + size]).ljust(size, b"\0")
            if symbol.name.startswith("??_C@"):
                if self.read(address, size) != ours:
                    self.found.append((origin, "string", f"original {self.text(address)!r}, ours {ours.split(bytes(1))[0]!r}"))
                continue
            original = self.read(address, size)
            if original is None:
                self.found.append((origin, symbol.name, f"0x{address:X} cannot be read"))
                continue
            pointers = {o - symbol.value: compiled.coff.symbols[i] for o, i, _ in section.relocations if symbol.value <= o <= symbol.value + size - 4}
            masked = {o + k for o in pointers for k in range(4)}
            wrong = [i for i in range(size) if ours[i] != original[i] and i not in masked]
            last = max([i + 1 for i in range(size) if ours[i]] + [o + 4 for o in pointers] + [0])
            if wrong and not (wrong[0] >= last and size - wrong[0] < 16):  # filled up to the next variable
                at = wrong[0] & ~3
                self.found.append((origin, symbol.name, f"0x{address:X} +0x{at:X}: original {original[at:at + 8].hex()}, ours {ours[at:at + 8].hex()}"))
            for offset, target in sorted(pointers.items()):
                value, addend = struct.unpack_from("<I", original, offset)[0], struct.unpack_from("<i", ours, offset)[0]
                if not self.executable.section_at(value):
                    self.found.append((origin, symbol.name, f"0x{address:X} +0x{offset:X}: original 0x{value:X}, ours {target.name}"))
                    continue
                if target.name.startswith("."):
                    target, addend = compiled.owner(target, addend)
                work.append((path, target, value - addend, f"{path.stem} {symbol.name}+0x{offset:X}"))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", default="tool04")
    parser.add_argument("sources", nargs="*", help="only the groups of these files")
    parser.add_argument("-f", "--functions", action="store_true", help="also list pointers to functions of another name")
    args = parser.parse_args()
    bootstrap.select(args.version)
    chosen = {(bootstrap.OBJECT_DIR / bootstrap.source_path(s)).with_suffix(".obj") for s in args.sources}
    objects = {p: Compiled(p) for p in sorted(Path(bootstrap.OBJECT_DIR).rglob("*.obj")) if p.stat().st_size}
    executable = load_executable(bootstrap.executable(bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")))
    comparison = Comparison(objects, executable, load_addresses()[0])
    count = 0
    for path, compiled in objects.items():
        if chosen and path not in chosen:
            continue
        for s in compiled.variables():
            if not GROUP.search(s.name):
                continue
            section = compiled.coff.sections[s.section - 1]
            pointers = {o - s.value: compiled.coff.symbols[i] for o, i, _ in section.relocations}
            name = pointers[0]
            text = bytes(compiled.coff.sections[name.section - 1].data[name.value:compiled.end(name)]).split(b"\0")[0]
            found = comparison.groups(text, bytes(section.data[s.value + 4:s.value + 12]))
            if len(found) == 1:
                count += 1
                comparison.compare(path, s, found[0], path.stem)
            else:
                print(f"{path.stem}: {text.decode()} is {len(found)} times in the original")
    for origin, name, difference in comparison.found:
        print(f"{origin}: {name}: {difference}")
    other = [(o, n, a) for n, a, o in comparison.functions if plain(n) not in {plain(x) for x in comparison.names.get(a, ())}]
    for origin, name, address in other if args.functions else ():
        print(f"{origin}: {name}: original 0x{address:X} {' '.join(sorted(comparison.names.get(address, ()))[:2])}")
    print(f"{count} groups, {len(comparison.seen)} variables compared, {len(comparison.found)} differences, {len(other)} functions of another name")


if __name__ == "__main__":
    main()
