#!/usr/bin/env python3
"""Compare the start values of variables with the original executable.

  tools/check_data.py -v profile                       every compiled object of that version
  tools/check_data.py -v profile main/main.cpp         only this file

The comparison of functions does not show a wrong number in a table or a wrong default setting. Build the version first.
Variables that the split doesn't know are left out, and so are the bytes that only fill up to the next variable."""
import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import bootstrap  # noqa: E402
from name_statics import COMPILER_NAMES, Compiled  # noqa: E402
from xbe import Xbe  # noqa: E402


def load_addresses():
    """{object: {variable or function: address}} and {name: address} for the names with a single address."""
    units = bootstrap.load_json(bootstrap.SPLIT_DIR / "units.json")
    everywhere = collections.defaultdict(set)
    for symbols in units.values():
        for name, entry in symbols.items():
            everywhere[name].add(entry["address"])
    return units, {name: min(a) for name, a in everywhere.items() if len(a) == 1}


def differences(compiled, symbols, addresses, xbe):
    """[(variable, address, offset, original, ours)] and the number of variables compared"""
    found, count = [], 0
    for s in compiled.variables():
        if s.section <= 0 or COMPILER_NAMES.search(s.name) or s.name not in symbols:
            continue
        section = compiled.coff.sections[s.section - 1]
        size, address = compiled.end(s) - s.value, symbols[s.name]["address"]
        size = min(size, symbols[s.name].get("size") or size)
        try:
            original = xbe.read(address, size)
        except (ValueError, IndexError, StopIteration, AttributeError):
            continue
        if original is None or len(original) < size:
            continue
        ours = bytes(section.data[s.value:s.value + size]).ljust(size, b"\0")
        count += 1
        pointers = set()
        for offset, index, _ in section.relocations:
            at = offset - s.value
            if not 0 <= at <= size - 4:
                continue
            pointers.update(range(at, at + 4))
            target = compiled.coff.symbols[index]
            value = int.from_bytes(original[at:at + 4], "little")
            addend = int.from_bytes(ours[at:at + 4], "little")
            if target.name.startswith("??_C@") and target.section > 0:
                text = bytes(compiled.coff.sections[target.section - 1].data[target.value:compiled.end(target)])
                there = xbe.read(value, len(text)) if value and xbe.section_at(value) else b""
                if there != text:
                    found.append((s.name, address, at, repr(there[:40]), repr(text[:40])))
            else:
                known = symbols.get(target.name, {}).get("address", addresses.get(target.name))
                if known is not None and known + addend != value:
                    found.append((s.name, address, at, f"0x{value:X}", f"{target.name}+0x{addend:X}"))
        wrong = [i for i in range(size) if original[i] != ours[i] and i not in pointers]
        if wrong and not (min(wrong) >= len(ours.rstrip(b"\0")) and min(wrong) >= size - 7):  # filled up to 8 bytes
            at = min(wrong) & ~3
            found.append((s.name, address, at, original[at:at + 8].hex(), ours[at:at + 8].hex()))
    return found, count


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", default="symbols")
    parser.add_argument("sources", nargs="*", help="only these files")
    args = parser.parse_args()
    bootstrap.select(args.version)
    args.sources = [bootstrap.source_path(s) for s in args.sources]
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
    xbe = Xbe(bootstrap.original(config, "xbe"))
    units, addresses = load_addresses()
    total = wrong = 0
    for entry in bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json").values():
        for source, unit in entry["objects"].items():
            path = (bootstrap.OBJECT_DIR / source).with_suffix(".obj")
            if args.sources and source not in args.sources or not path.exists():
                continue
            symbols = units.get(unit) or units.get(re.sub(r"\.obj$", "", unit)) or {}
            found, count = differences(Compiled(path), symbols, addresses, xbe)
            total += count
            wrong += len({name for name, *_ in found})
            for name, address, at, original, ours in found:
                print(f"{source}: {name} (0x{address:X}) +0x{at:X}: original {original}, ours {ours}")
    print(f"{total} variables compared, {wrong} differ")
    return wrong != 0


if __name__ == "__main__":
    sys.exit(main())
