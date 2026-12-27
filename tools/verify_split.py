#!/usr/bin/env python3
"""Check the split objects against the original: applying every relocation must give back its bytes."""

import argparse
import collections
import json
import struct
import sys
from pathlib import Path

from coff import Coff
from xbe import load as load_executable

DIR32, REL32 = 6, 20


class SplitReferences:
    """Distinguish COFF symbols from names delink attaches to absolute image addresses."""
    def __init__(self, model, units, strict=True):
        self.strict = strict
        self.public = collections.defaultdict(set)
        self.private = collections.defaultdict(set)
        for entry in model["functions"]:
            table = self.public if entry["public"] else self.private
            table[entry["name"]].add(entry["start"])
        for entry in model["names"]:
            table = self.public if entry["public"] else self.private
            table[entry["name"]].add(entry["addr"])
            for alias in entry.get("public_aliases", ()):
                self.public[alias].add(entry["addr"])
        for kind, name in (("DATA", "data"), ("CONST", "const"), ("BSS", "bss")):
            start = next(s["start"] for s in model["segments"] if s["class"] == kind)
            self.public[f"__delink_ida_{name}_start"].add(start)
        self.image_references = 0
        if not strict:
            return
        self.assigned = set()
        for symbols in units.values():
            for name, entry in symbols.items():
                self.assigned.add((name, entry["address"]))
                if entry["scope"] == "global":
                    self.public[name].add(entry["address"])
        self.absolute = {r["addr"]: r["target"] for r in model["relocations"]
                         if r["type"] == "OFF32" and r["size"] == 4}

    def matches(self, xbe, local, target, kind, site, addend, wanted):
        base = (wanted - addend + (site + 4 if kind == REL32 else 0)) & 0xFFFFFFFF
        name = target.name
        if not self.strict:
            # The original reports use every linked address for a name, including folded copies.
            return (base in self.public.get(name, ()) or base in self.private.get(name, ()) or
                    name in local and base == local[name]["address"])
        if target.section == -1:
            return base == target.value
        if target.section > 0:
            entry = local.get(name)
            if not entry:
                return False
            if base == entry["address"]:
                return True
            # A map can give two identical constants the same private name
            # in one object. Its symbol table can represent only one copy.
            if target.storage != 3 or entry.get("section") != ".rdata" or (name, base) in self.assigned:
                return False
            section = xbe.section(".rdata")
            if not section.va <= base <= section.raw_end - entry["size"] or \
                    xbe.read(base, entry["size"]) != xbe.read(entry["address"], entry["size"]):
                return False
        elif target.section == 0 and target.storage == 2:
            if base in self.public.get(name, ()):
                return True
        else:
            return False
        # An undefined entry can denote an address inside the linked image,
        # including a private table. Its name alone cannot establish linkage.
        if kind != DIR32 or self.absolute.get(site) != wanted or base not in self.private.get(name, ()):
            return False
        self.image_references += 1
        return True


def check_functions(unit, entries, symbols):
    """Replaying relocations alone would miss a function omitted from the object entirely."""
    expected = {name for name, entry in entries.items() if "section" not in entry}
    found = collections.Counter(s.name for s in symbols if s and s.section > 0 and s.type == 0x20)
    for name in sorted(expected | found.keys()):
        count = int(name in expected)
        if found[name] != count:
            raise SystemExit(f"{unit}: {name}: expected {count} function definitions, found {found[name]}")


def check_sections(unit, entries, coff):
    """Check the linkage and bounds of each definition, including zero-filled data."""
    defined = {}
    for symbol in coff.symbols:
        if not symbol or symbol.section <= 0 or symbol.name not in entries:
            continue
        if symbol.name in defined:
            raise SystemExit(f"{unit}: duplicate definition for {symbol.name}")
        defined[symbol.name] = symbol
        scope = entries[symbol.name]["scope"]
        if symbol.storage != (2 if scope == "global" else 3):
            raise SystemExit(f"{unit}: expected {scope} linkage for {symbol.name}")
    ranges = collections.defaultdict(list)
    for name, entry in entries.items():
        symbol = defined.get(name)
        if not symbol:
            raise SystemExit(f"{unit}: no definition for {name}")
        expected = entry.get("section", ".text")
        if symbol.section > len(coff.sections):
            raise SystemExit(f"{unit}: invalid section for {name}")
        section = coff.sections[symbol.section - 1]
        end = symbol.value + entry["size"]
        if section.name != expected or not symbol.value < end <= section.size:
            raise SystemExit(f"{unit}: {name} does not fit in {expected}")
        ranges[symbol.section].append((symbol.value, end))

    # A relocation in padding or an unclaimed gap would never enter the byte comparison.
    for number, section in enumerate(coff.sections, 1):
        if not section.relocations:
            continue
        allowed = (DIR32, REL32) if section.name == ".text" else (DIR32,)
        definitions = iter(sorted(ranges[number]))
        current = next(definitions, None)
        previous_end = 0
        for offset, index, kind in sorted(section.relocations):
            while current and current[1] < offset + 4:
                current = next(definitions, None)
            target = coff.symbols[index] if 0 <= index < len(coff.symbols) else None
            if not current or offset < current[0] or offset < previous_end or \
                    kind not in allowed or section.name == ".bss" or target is None:
                raise SystemExit(f"{unit}: invalid relocation in {section.name} at +{offset:#x}")
            previous_end = offset + 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbe", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--strict", action="store_true", help="verify the complete inventory and linkage of a reconstructed Xbox map")
    args = parser.parse_args()

    xbe = load_executable(args.xbe)
    model = json.loads((args.work / "delink.json").read_text())
    units = json.loads((args.work / "units.json").read_text())
    references = SplitReferences(model, units, args.strict)

    checked = bad = relocations = 0
    for unit, symbols in units.items():
        coff = Coff(args.out / unit)
        if args.strict:
            check_functions(unit, symbols, coff.symbols)
            check_sections(unit, symbols, coff)
        for symbol in coff.symbols:
            if symbol is None or symbol.section <= 0 or symbol.name not in symbols:
                continue
            entry = symbols[symbol.name]
            section = coff.sections[symbol.section - 1]
            if section.name == ".bss":
                continue
            start, size = symbol.value, entry["size"]
            data = bytearray(section.data[start:start + size])
            original = xbe.read(entry["address"], size)
            good = True
            for offset, index, kind in section.relocations:
                if not start <= offset < start + size:
                    continue
                relocations += 1
                at = offset - start
                addend, = struct.unpack_from("<I", data, at)
                wanted, = struct.unpack_from("<I", original, at)
                if not references.matches(xbe, symbols, coff.symbols[index], kind, entry["address"] + at, addend, wanted):
                    good = False
                data[at:at + 4] = original[at:at + 4]
            if not good or data != original:
                bad += 1
                if bad <= 10:
                    print(f"MISMATCH {unit} {symbol.name}")
            checked += 1
    note = f" ({references.image_references} image references checked by relocation site)" if args.strict else ""
    print(f"{checked} symbols and {relocations} relocations checked, {bad} mismatches{note}")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
