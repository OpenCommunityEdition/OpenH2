#!/usr/bin/env python3
"""List original-engine Halo Script callbacks and compare signatures with Vista.

    python tools/mcc_hs.py [--vista path/to/halo2.exe] > build/mcc_release/hs.tsv

Columns are MCC VA, size, script index, script name, role, Vista VA, Vista unit,
Vista symbol. A shared callback can have many rows. Names are cross-build hints.
"""
import argparse
import hashlib
import struct
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

import mcc
from mcc_inventory import text_range, vista_symbols
from mcc_vtables import method_bounds
from pe64_survey import Image, functions_of

# The compare and RIP-relative load in hs_function_get at 180d42d10.
MCC_TABLE = 0x181cd7710
MCC_COUNT = 0x181827de8
# hs_function_table and hs_function_table_count in the checked-in Vista map.
VISTA_TABLE = 0xceb960
VISTA_COUNT = 0xbb5418


class Definition(NamedTuple):
    name: str
    result: int
    parameters: tuple
    parse: int
    evaluate: int

    @property
    def signature(self):
        return self.name, self.result, self.parameters


def definitions(image, table, count):
    """Read hs_function_definition from hs/hs.h with pointer alignment for the given image."""
    def offset(address):
        value = image.offset(address - image.base)
        if value is None:
            raise ValueError(f"Unmapped HS pointer at {address:x}")
        return value

    word = "Q" if image.wide else "I"
    size = struct.calcsize(word)
    low, high, _ = text_range(image)
    total, = struct.unpack_from("<I", image.data, offset(count))
    if not 0 < total < 32768:
        raise ValueError(f"Invalid HS table size {total}")
    for address in struct.unpack_from(f"<{total}{word}", image.data, offset(table)):
        at = offset(address)
        result, = struct.unpack_from("<H", image.data, at)
        name, = struct.unpack_from("<" + word, image.data, at + size)
        parse, evaluate = struct.unpack_from("<2" + word, image.data, at + 3 * size)
        if not low <= parse < high or (evaluate and not low <= evaluate < high):
            raise ValueError(f"Invalid HS callback at {address:x}")
        start = offset(name)
        end = image.data.find(b"\0", start, start + 256)
        if end <= start:
            raise ValueError(f"Invalid HS name at {address:x}")
        text = image.data[start:end].decode("ascii")
        n, = struct.unpack_from("<H", image.data, at + 7 * size)
        if n > 64:
            raise ValueError(f"Invalid HS argument count {n} at {address:x}")
        types = struct.unpack_from(f"<{n}H", image.data, at + 7 * size + 2)
        yield Definition(text, result, types, parse, evaluate)


def callback_sizes(image, rows):
    pointers = {a for row in rows for a in (row.parse, row.evaluate) if a}
    pdata = {a: parts[-1][1] for a, parts in functions_of(image).items()}
    result = {a: end - a for a, (end, _) in method_bounds(image, pdata, pointers)}
    if missing := pointers - result.keys():
        raise ValueError(f"Unresolved HS callback at {min(missing):x}")
    return result


def script_sizes(image):
    """Only the original DLL's table is used to count the distinct bounded callbacks."""
    return callback_sizes(image, definitions(image, MCC_TABLE, MCC_COUNT))


def callback_hints(current, old):
    index = defaultdict(list)
    for row in old:
        index[row.signature].append(row)
    forward, reverse = defaultdict(set), defaultdict(set)
    for row in current:
        candidates = index.get(row.signature, [])
        if len(candidates) != 1:
            continue
        other = candidates[0]
        for a, b in ((row.parse, other.parse), (row.evaluate, other.evaluate)):
            if a and b:
                forward[a].add(b)
                reverse[b].add(a)
    return {a: b for a, matches in forward.items() if len(matches) == 1
            for b in matches if len(reverse[b]) == 1}


def report(vista):
    image = Image(mcc.DLL)
    if hashlib.sha256(image.data).hexdigest() != mcc.DIGEST:
        raise ValueError(f"Unexpected SHA-256 for {mcc.DLL}")
    rows = list(definitions(image, MCC_TABLE, MCC_COUNT))
    sizes = callback_sizes(image, rows)
    hints, symbols = {}, {}
    if vista:
        old = Image(vista)
        if old.wide:
            raise ValueError("Expected a 32-bit Vista executable")
        hints = callback_hints(rows, definitions(old, VISTA_TABLE, VISTA_COUNT))
        symbols = vista_symbols()
    for index, row in enumerate(rows):
        for role, address in (("parse", row.parse), ("evaluate", row.evaluate)):
            if address:
                target = hints.get(address, 0)
                unit, name = symbols.get(target, ("-", "-"))
                print(f"{address:x}", sizes[address], index, row.name, role, f"{target:x}",
                      unit or "-", name, sep="\t")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--vista", type=Path)
    report(parser.parse_args().vista)
