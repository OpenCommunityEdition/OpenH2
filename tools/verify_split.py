#!/usr/bin/env python3
"""Check the split objects against the original: applying every relocation must give back its bytes."""

import argparse
import collections
import json
import struct
import sys
from pathlib import Path

from coff import Coff
from xbe import Xbe

REL32 = 20


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbe", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()

    xbe = Xbe(args.xbe)
    model = json.loads((args.work / "delink.json").read_text())
    units = json.loads((args.work / "units.json").read_text())
    addresses = collections.defaultdict(set)
    for entry in model["functions"]:
        addresses[entry["name"]].add(entry["start"])
    for entry in model["names"]:
        addresses[entry["name"]].add(entry["addr"])
    for kind, name in (("DATA", "data"), ("CONST", "const"), ("BSS", "bss")):
        addresses[f"__delink_ida_{name}_start"] = {next(s["start"] for s in model["segments"] if s["class"] == kind)}

    checked = bad = relocations = 0
    for unit, symbols in units.items():
        coff = Coff(args.out / unit)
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
                name = coff.symbols[index].name
                targets = {symbols[name]["address"]} if name in symbols else set()
                targets |= addresses.get(name, set())
                addend, = struct.unpack_from("<I", data, at)
                values = {(t + addend - (entry["address"] + at + 4 if kind == REL32 else 0)) & 0xFFFFFFFF
                          for t in targets}
                wanted, = struct.unpack_from("<I", original, at)
                if wanted not in values:
                    good = False
                data[at:at + 4] = original[at:at + 4]
            if not good or data != original:
                bad += 1
                if bad <= 10:
                    print(f"MISMATCH {unit} {symbol.name}")
            checked += 1
    print(f"{checked} symbols and {relocations} relocations checked, {bad} mismatches")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
