#!/usr/bin/env python3
"""Locate original-engine virtual methods in the MCC executable using Vista classes.

    python tools/mcc_vtables.py --vista ../H2Vsymbolexe/halo2.exe

Only unambiguous primary vtables with at least one named Vista method in an original
source unit participate. Pointers also used by runtime and Havok classes are excluded.
An equal slot index in a same-length table is a name hint, never proof of identity.
Tables with changed lengths yield method addresses without transposing slot names.

Output tables in build/mcc_release/inventory, or the directory passed to --out:
  vtables.tsv   MCC table VA, RTTI name, slot count, Vista table VA, slot count
  methods.tsv   MCC method VA, end, bytes, boundary, table VA, slot (zero-based),
                Vista method VA, Vista unit, Vista decorated name
All addresses are hexadecimal. A repeated method has one row per table and slot.
"""
import argparse
import bisect
import hashlib
import re
import struct
from collections import Counter, defaultdict
from pathlib import Path

import capstone

import mcc
from mcc_inventory import VISTA, leaf_end, text_range, vista_symbols
from pe64_survey import Image, classes_of, functions_of


def table_map(lines):
    result = defaultdict(set)
    for line in lines:
        fields = line.split()
        if len(fields) < 5 or not fields[1].startswith("d"):
            continue
        name = fields[4]
        if name.startswith("??_7") and name.endswith("6B@"):
            result[name[4:-3]].add(int(fields[0], 16))
    return {name: next(iter(addresses)) for name, addresses in result.items() if len(addresses) == 1}


def table_slots(image, address):
    low, high, _ = text_range(image)
    at = image.offset(address - image.base)
    if at is None:
        return ()
    slots = []
    word = "<Q" if image.wide else "<I"
    while at + struct.calcsize(word) <= len(image.data):
        pointer, = struct.unpack_from(word, image.data, at)
        if not low <= pointer < high:
            break
        slots.append(pointer)
        at += struct.calcsize(word)
    return tuple(slots)


def class_key(rtti):
    # Only translate the 64-bit pointer qualifier in template arguments.
    return re.sub(r"PE([AB][UV])", r"P\1", rtti[4:])


def third_party(name):
    return name.startswith(("hk", "?$hk", "type_info@@", "ROCKALL_")) or "@std@@" in name


def member(decorated, name):
    return (decorated.startswith(("??_G" + name, "??_E" + name))
            or decorated.partition("@")[2].startswith(name))


def matching_tables(current, vista, symbols):
    """Reject ambiguous RTTI names, and require direct evidence of a class in a known Vista unit."""
    names = Counter(name for name, _ in current.values())
    for address, (name, methods) in current.items():
        if names[name] != 1 or third_party(name) or name not in vista:
            continue
        old, slots = vista[name]
        if not any(s in symbols and symbols[s][0] and member(symbols[s][1], name) for s in slots):
            continue
        yield address, name, methods, old, slots


def method_bounds(image, pdata, addresses):
    """Look up complete unwind groups or decode directly referenced leaves in gaps."""
    starts = sorted(pdata.keys() | addresses)
    low, high, bias = text_range(image)
    targets = set(starts)
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    unwind = sorted(pdata)
    for a in sorted(addresses):
        if a in pdata:
            yield a, (pdata[a], "pdata")
            continue
        index = bisect.bisect_left(unwind, a)
        if a % 16 or not low <= a < high or index and pdata[unwind[index - 1]] > a:
            continue
        pos = bisect.bisect_right(starts, a)
        stop = starts[pos] if pos < len(starts) else high
        code = image.data[a + bias:min(a + 4096, stop) + bias]
        result = leaf_end(decoder, code, a, stop, targets)
        if result is not None:
            end, how = result
            yield a, (end, "direct-" + how)


def slot_hints(tables, bounds, symbols):
    """Suppress contradictory assignments, including folded functions on either platform."""
    forward, backward = defaultdict(set), defaultdict(set)
    for _, _, current, _, old in tables:
        if len(current) != len(old):
            continue
        for a, b in zip(current, old):
            if a in bounds and b in symbols and symbols[b][0]:
                forward[a].add(b)
                backward[b].add(a)
    hints = {}
    for a, candidates in forward.items():
        if len(candidates) == 1:
            b = next(iter(candidates))
            if len(backward[b]) == 1:
                hints[a] = b
    return hints


def source_classes(names, symbols):
    """Find exact Vista class names attached to compiler-decorated methods of a known source unit."""
    owned = set()
    for unit, symbol in symbols.values():
        if not unit or not symbol.startswith("?"):
            continue
        tail = symbol[4:] if symbol.startswith(("??_E", "??_G")) else symbol.partition("@")[2]
        # Nested template arguments can contain several @@ terminators.
        pos = tail.find("@@")
        while pos != -1:
            name = tail[:pos + 2]
            if name in names:
                owned.add(name)
                break
            pos = tail.find("@@", pos + 1)
    return owned


def asserted_methods(current, names, symbols, asserted):
    """Select unique, source-backed classes with an original assertion in at least one MCC method."""
    owned = source_classes(names, symbols)
    counts = Counter(name for name, _ in current.values())
    return {a for name, slots in current.values()
            if name in owned and counts[name] == 1 and not third_party(name)
            and any(p in asserted for p in slots) for a in slots}


def read_tables(image):
    current = {t: (class_key(rtti), table_slots(image, t)) for t, rtti, count in classes_of(image) if count}
    old = table_map((VISTA / "map.txt").read_text(encoding="utf-8").splitlines())
    return current, old, vista_symbols()


def bounded_methods(image, current, candidates):
    excluded = {p for name, slots in current.values() if third_party(name) for p in slots}
    addresses = {p for _, slots in current.values() for p in slots}
    pdata = {a: pieces[-1][1] for a, pieces in functions_of(image).items()}
    return {a: value for a, value in method_bounds(image, pdata, addresses)
            if a in candidates and a not in excluded}


def vtable_sizes(image, asserted):
    """Conservative inventory without the Vista EXE. Pass only direct original assertions as anchors."""
    current, names, symbols = read_tables(image)
    addresses = asserted_methods(current, names, symbols, asserted)
    bounds = bounded_methods(image, current, addresses)
    return {a: end - a for a, (end, _) in bounds.items()}


def survey(image, vista):
    if not image.wide or vista.wide:
        raise ValueError("Expected MCC x64 and Vista x86 images")
    current, names, symbols = read_tables(image)
    old = {name: (t, table_slots(vista, t)) for name, t in names.items()}
    tables = list(matching_tables(current, old, symbols))
    if not tables:
        raise ValueError("No corresponding virtual tables found. Check the Vista build.")
    candidates = {p for _, _, slots, _, _ in tables for p in slots}
    bounds = bounded_methods(image, current, candidates)
    hints = slot_hints(tables, bounds, symbols)
    return tables, bounds, hints, symbols


def run(out, path):
    image = Image(mcc.DLL)
    if hashlib.sha256(image.data).hexdigest() != mcc.DIGEST:
        raise ValueError(f"Unexpected SHA-256 for {mcc.DLL}")
    tables, bounds, hints, symbols = survey(image, Image(path))
    out.mkdir(parents=True, exist_ok=True)
    with (out / "vtables.tsv").open("w", encoding="utf-8") as summary, \
            (out / "methods.tsv").open("w", encoding="utf-8") as methods:
        for t, name, slots, v, old in tables:
            print(f"{t:x}", name, len(slots), f"{v:x}", len(old), sep="\t", file=summary)
            for i, a in enumerate(slots):
                if a not in bounds:
                    continue
                end, kind = bounds[a]
                b = hints.get(a)
                unit, symbol = symbols[b] if b else ("-", "-")
                print(f"{a:x}", f"{end:x}", end - a, kind, f"{t:x}", i, f"{b:x}" if b else "-",
                      unit, symbol, sep="\t", file=methods)
    print(f"{len(tables)} class tables, {len(bounds)} distinct bounded methods, "
          f"{len(hints)} slot name hints. No changes to the map or matching totals.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=mcc.BUILD / "inventory")
    parser.add_argument("--vista", required=True, type=Path, help="32-bit Halo 2 Vista executable")
    options = parser.parse_args()
    run(options.out, options.vista)
