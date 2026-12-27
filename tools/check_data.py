#!/usr/bin/env python3
"""Compare the start values of variables with the original executable.

  tools/check_data.py -v profile                       every compiled object of that version
  tools/check_data.py -v profile main/main.cpp         only this file
  tools/check_data.py -v tu15_debug --all-symbols      include literals, template data and guards

The comparison of functions does not show a wrong number in a table or a wrong default setting. Build the version first.
Bytes that only fill up to the next variable don't count. With -u it also lists what cannot be compared: variables of our
objects without an address in the original (see tools/name_statics.py), variables of the original that ours lack, and parts of
the original's data that belong to none of our variables.

For the TU1.5 Debug XBE, CodeView sizes separate data from padding, and the summary reports incomplete comparisons and
unresolved pointers. Use --all-symbols to include compiler-generated data and compare section and linkage."""
import argparse
import bisect
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import bootstrap  # noqa: E402
from codeview import data_sizes  # noqa: E402
from name_statics import COMDAT, COMPILER_NAMES, Compiled  # noqa: E402
from split import DIR32, literal_size  # noqa: E402
from verify_matches import TU_VERSION, load_addresses as load_strict_addresses  # noqa: E402
from verify_matches import original_xbe, pooled_value, unique_definitions  # noqa: E402
from xbe import load as load_executable  # noqa: E402


def plain(name):
    """The name without the number of an unnamed namespace, which depends on the path of the file"""
    return re.sub(r"\?A0x[0-9a-f]{8}@", "?A0x@", name)


def load_addresses():
    """{object: {variable or function: address}} and {name: address} for the names with a single address."""
    units = {unit: {plain(name): entry for name, entry in symbols.items()}
             for unit, symbols in bootstrap.load_json(bootstrap.SPLIT_DIR / "units.json").items()}
    everywhere = collections.defaultdict(set)
    for symbols in units.values():
        for name, entry in symbols.items():
            everywhere[name].add(entry["address"])
    return units, {name: min(a) for name, a in everywhere.items() if len(a) == 1}


def pointer_differs(name, addend, value, symbols, addresses, xbe):
    """Whether the original's pointer `value` leads elsewhere than ours, to `name` + `addend`."""
    known = symbols.get(name, {}).get("address", addresses.get(name))
    if known is None or known + addend == value:
        return False
    if xbe.section_at(value) and xbe.read(value, 1) == b"\xE9":
        # the jump table of an incrementally linked build leads to the function
        value += 5 + int.from_bytes(xbe.read(value + 1, 4), "little", signed=True)
    return known + addend != value


def differences(compiled, symbols, addresses, xbe, layout=None):
    """[(variable, address, offset, original, ours)] and the number of variables compared"""
    found, count = [], 0
    for s in compiled.variables():
        name = plain(s.name)
        if s.section <= 0 or COMPILER_NAMES.search(name) or name not in symbols:
            continue
        section = compiled.coff.sections[s.section - 1]
        size, address = compiled.end(s) - s.value, symbols[name]["address"]
        if layout:
            contents = bytes(section.data[s.value:s.value + size]).ljust(size, b"\0")
            relocated = max((r[0] - s.value for r in section.relocations if s.value <= r[0] < s.value + size), default=-1)
            found += layout.check_size(name, address, contents, relocated)
            size = min(size, max(1, layout.room(address)))
        else:
            size = min(size, symbols[name].get("size") or size)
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
                    found.append((name, address, at, repr(there[:40]), repr(text[:40])))
            else:
                if pointer_differs(plain(target.name), addend, value, symbols, addresses, xbe):
                    found.append((name, address, at, f"0x{value:X}", f"{target.name}+0x{addend:X}"))
        wrong = [i for i in range(size) if original[i] != ours[i] and i not in pointers]
        if wrong and not (min(wrong) >= len(ours.rstrip(b"\0")) and min(wrong) >= size - 7):  # filled up to 8 bytes
            at = min(wrong) & ~3
            found.append((name, address, at, original[at:at + 8].hex(), ours[at:at + 8].hex()))
    return found, count


def unmatched(compiled, symbols):
    """Sentences about the variables that only one side has"""
    ours = {plain(s.name) for s in compiled.variables()}
    # The linker leaves out unused variables that have a section of their own.
    droppable = {plain(s.name) for s in compiled.variables() if compiled.coff.sections[s.section - 1].flags & COMDAT}
    return [f"{s} has no address" for s in sorted(ours - droppable - symbols.keys()) if not COMPILER_NAMES.search(s)] + \
        [f"{s} (0x{e['address']:X}) is missing in ours" for s, e in symbols.items()
         if "section" in e and s not in ours and not COMPILER_NAMES.search(s) and not s.startswith(("??_", "data_"))]


class Layout:
    """Where the variables of the original begin, and which parts of its data ours cover."""

    def __init__(self, units, xbe):
        self.xbe = xbe
        self.owner = {e["address"]: (unit, name) for unit, symbols in units.items() for name, e in symbols.items() if "section" in e}
        self.starts = sorted(self.owner)
        self.covered = {}

    def room(self, address):
        """Bytes up to the next variable"""
        i = bisect.bisect_right(self.starts, address)
        section = self.xbe.section_at(address)
        return min(self.starts[i] if i < len(self.starts) else section.end, section.end) - address

    def check_size(self, name, address, contents, relocated):
        """The difference if ours is larger than the original's by more than what fills up to the next variable."""
        self.covered[address] = max(len(contents), self.covered.get(address, 0))
        room = self.room(address)
        if room < len(contents) and (len(contents) - room >= 8 or contents[room:].strip(b"\0") or relocated >= room):
            return [(name, address, room, f"ends (next: {self.owner.get(address + room, ('', '?'))[1]})", f"0x{len(contents):X} bytes")]
        return []

    def gaps(self):
        """[(address, size, unit, name)] of the parts behind variables of ours that none of our variables cover"""
        for address, size in sorted(self.covered.items()):
            room = self.room(address)
            rest = self.xbe.read(address + size, room - size) if room > size else b""
            if len(rest) >= 16 or rest.strip(b"\0"):
                yield address + size, len(rest), *self.owner[address]


def check_data(args):
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
    xbe = load_executable(bootstrap.executable(config))
    units, addresses = load_addresses()
    layout = Layout(units, xbe)
    total = wrong = unknown = 0
    for entry in bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json").values():
        for source, unit in entry["objects"].items():
            path = (bootstrap.OBJECT_DIR / source).with_suffix(".obj")
            if args.sources and source not in args.sources or not path.exists():
                continue
            symbols = units.get(unit) or units.get(re.sub(r"\.obj$", "", unit)) or {}
            compiled = Compiled(path)
            found, count = differences(compiled, symbols, addresses, xbe, layout)
            absent = unmatched(compiled, symbols)
            unknown += len(absent)
            for text in absent if args.unknown else ():
                print(f"{source}: {text}")
            total += count
            wrong += len({name for name, *_ in found})
            for name, address, at, original, ours in found:
                print(f"{source}: {name} (0x{address:X}) +0x{at:X}: original {original}, ours {ours}")
    gaps = list(layout.gaps()) if not args.sources else []
    for address, size, unit, name in gaps if args.unknown else ():
        print(f"{unit}: 0x{address:X}, 0x{size:X} bytes after {name}: {xbe.read(address, min(size, 16)).hex()}")
    print(f"{total} variables compared, {wrong} differ; {unknown} without a counterpart, {len(gaps)} gaps")
    return wrong != 0


def selected_data(symbols, all_symbols=False):
    """Named data definitions counted in a TU unit, optionally including compiler-generated ones."""
    return {name: entry for name, entry in symbols.items()
            if "section" in entry and (all_symbols or not COMPILER_NAMES.search(name))}


def strict_differences(compiled, symbols, addresses, xbe, mappings=None, *, all_symbols=False, checked_bytes=None, layout=None):
    """Compare the available bytes, reporting short spans separately from mismatched values."""
    found, count = [], 0
    unresolved = collections.Counter()
    partial = {}
    mappings = mappings or {}
    original_names = {base: target for target, base in mappings.items()}
    sizes = data_sizes(compiled.coff)
    folded = addresses.folded_locals(compiled, symbols)
    selected = selected_data(symbols, all_symbols)
    wanted = {mappings.get(name, name) for name in selected}
    definitions = unique_definitions(s for s in compiled.variables() if s.name in wanted)
    seen = set()
    for name, entry in selected.items():
        s = definitions.get(mappings.get(name, name))
        if not s:
            continue
        if s.name in seen:
            raise ValueError(f"duplicate comparison for {s.name}")
        seen.add(s.name)
        section = compiled.coff.sections[s.section - 1]
        if layout is not None:
            # Zero-initialized storage can have the right value in the wrong section.
            expected = (entry["scope"], entry["section"])
            actual = ("global" if s.storage == 2 else "static", section.name)
            if actual != expected:
                layout[name] = (expected, actual)
        address = entry["address"]
        available = compiled.end(s) - s.value
        if section.name != ".bss":
            available = min(available, len(section.data) - s.value)
        available = min(available, sizes.get(s, available))
        size = min(available, entry["size"])
        required = max(sizes.get(s, 0), entry["size"] if entry.get("exact_size") else 0, literal_size(s.name) or 0)
        if size < required:
            partial[s.name] = (max(size, 0), required)
        if size <= 0:
            continue
        original_section = xbe.section_at(address)
        if not original_section or address + size > original_section.end:
            raise ValueError(f"{name} at {address:#x} exceeds the XBE section")
        original = xbe.read(address, size)
        ours = bytes(section.data[s.value:s.value + size]).ljust(size, b"\0")
        count += 1
        pointers = set()
        unchecked = 0
        for offset, index, kind in section.relocations:
            at = offset - s.value
            if at + 4 <= 0 or at >= size:
                continue
            if kind != DIR32 or at < 0 or at + 4 > available or not pointers.isdisjoint(range(at, at + 4)):
                raise ValueError(f"{name}: invalid data relocation at +{at:#x}")
            pointers.update(range(at, at + 4))
            if not 0 <= index < len(compiled.coff.symbols) or compiled.coff.symbols[index] is None:
                raise ValueError(f"{name}: invalid symbol index {index} at +{at:#x}")
            if at + 4 > size:
                # The inferred split boundary cuts through a valid compiled pointer.
                partial[s.name] = (at, max(required, at + 4))
                unresolved[s.name] += 1
                unchecked += size - at
                continue
            value = int.from_bytes(original[at:at + 4], "little")
            addend = int.from_bytes(ours[at:at + 4], "little", signed=True)
            target, addend = compiled.owner(compiled.coff.symbols[index], addend)
            if target.name.startswith("??_C@") and target.section > 0:
                if not pooled_value(xbe, compiled, target, (value - addend) & 0xFFFFFFFF, addresses.literals):
                    found.append((s.name, address, at, f"0x{value:X}", f"{target.name}+0x{addend:X}"))
            else:
                known = addresses.resolve(original_names.get(target.name, target.name), symbols, target, folded)
                if known is None:
                    unresolved[s.name] += 1
                    unchecked += 4
                elif (known + addend) & 0xFFFFFFFF != value:
                    found.append((s.name, address, at, f"0x{value:X}", f"{target.name}+0x{addend:X}"))
        if checked_bytes is not None:
            checked_bytes[entry["section"]] += size - unchecked
        wrong = [i for i in range(size) if original[i] != ours[i] and i not in pointers]
        if wrong:
            at = min(wrong) & ~3
            found.append((s.name, address, at, original[at:at + 8].hex(), ours[at:at + 8].hex()))
    return found, count, unresolved, partial


def check_tu_data(args):
    xbe = original_xbe()
    generation = bootstrap.split_generation()
    units, addresses = load_strict_addresses()
    total = wrong = unchecked = incomplete = expected = expected_bytes = misplaced = 0
    checked_bytes = collections.Counter()
    project = bootstrap.comparison_project(units)
    unknown = set(args.sources) - {u["metadata"]["source_path"] for u in project["units"]}
    if unknown:
        raise SystemExit(f"{args.version}: no object for {', '.join(sorted(unknown))}")
    for unit in project["units"]:
        source = unit["metadata"]["source_path"]
        if args.sources and source not in args.sources:
            continue
        symbols = units[unit["target_path"].removeprefix("target/")]
        expected_data = selected_data(symbols, args.all_symbols)
        expected += len(expected_data)
        expected_bytes += sum(entry["size"] for entry in expected_data.values())
        path = bootstrap.BUILD_DIR / unit.get("base_path", "")
        if not path.is_file():
            continue
        layout = {}
        found, count, unresolved, partial = strict_differences(
            Compiled(path), symbols, addresses, xbe, unit.get("symbol_mappings"),
            all_symbols=args.all_symbols, checked_bytes=checked_bytes, layout=layout if args.all_symbols else None)
        total += count
        wrong += len({name for name, *_ in found})
        incomplete += len(partial)
        misplaced += len(layout)
        for name, (target, actual) in layout.items():
            print(f"{source}: {name}: original {' '.join(target)}, compiled {' '.join(actual)}")
        for name, (size, declared) in partial.items():
            print(f"{source}: {name}: compared {size} of {declared} expected bytes")
        for name, number in unresolved.items():
            print(f"{source}: {name}: {number} unresolved pointer{'s' if number != 1 else ''}")
            unchecked += number
        for name, address, at, original, ours in found:
            print(f"{source}: {name} (0x{address:X}) +0x{at:X}: original {original}, ours {ours}")
    if generation != bootstrap.split_generation():
        raise SystemExit(f"{args.version}: the split changed during comparison. Rerun after bootstrap.py finishes.")
    noun = "data symbols" if args.all_symbols else "variables"
    print(f"{total} {noun} compared, {wrong} differ")
    if args.all_symbols:
        print(f"{sum(checked_bytes.values())} of {expected_bytes} bytes in named ranges checked "
              f"({checked_bytes['.bss']} zero-initialized)")
        print(f"Definitions with a different section or linkage: {misplaced}")
    if expected != total:
        print(f"Compared {total} of {expected} named data definitions in the split")
    if incomplete:
        print(f"Partially checked declarations: {incomplete}")
    if unchecked:
        print(f"{unchecked} pointer destination{'s' if unchecked != 1 else ''} could not be checked")
    return wrong != 0 or misplaced != 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", default="symbols")
    parser.add_argument("sources", nargs="*", help="only these files")
    parser.add_argument("-u", "--unknown", action="store_true", help="also list what cannot be compared (legacy comparison)")
    parser.add_argument("--all-symbols", action="store_true",
                        help="include compiler-generated data and check section and linkage (TU1.5 Debug only)")
    args = parser.parse_args()
    bootstrap.select(args.version)
    args.sources = [bootstrap.source_path(s) for s in args.sources]
    if args.version == TU_VERSION:
        if args.unknown:
            parser.error("--unknown is only supported by the legacy data comparison")
        return check_tu_data(args)
    if args.all_symbols:
        parser.error("--all-symbols requires the TU1.5 Debug XBE (-v tu15_debug); other Xbox and Windows targets use the legacy comparison")
    return check_data(args)


if __name__ == "__main__":
    sys.exit(main())
