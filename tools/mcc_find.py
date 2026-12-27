#!/usr/bin/env python3
"""Find candidates for new MCC map entries from MSVC /Gy objects.

    python tools/mcc_find.py math/real_math.cpp [--object build/trial.obj]
    python tools/mcc_find.py math/real_math.cpp --range 180d1d000 180d2c000

Print proposals for review. A unique code pattern is evidence for a name, not proof of source ownership.
The search checks all literal bytes and recovers unknown symbols from the linked displacements.
"""

import argparse
import bisect
import collections
import hashlib
import itertools
import struct
import sys
import tempfile
from pathlib import Path

import mcc
from pe64_survey import Image, functions_of


def recover(code, references, linked, va, base, known, *, tls=None):
    """Return inferred references, or None on any conflict with a local label, the map or another use."""
    result = {}
    for at, kind, name, local in references:
        if kind == 1:
            fmt, origin = "<Q", 0
        elif kind == 3:
            fmt, origin = "<I", base
        elif kind == 11 and tls is not None:
            fmt, origin = "<I", tls[0]
        elif 4 <= kind <= 9:
            fmt, origin = "<i", va + at + kind
        else:
            return None
        value, = struct.unpack_from(fmt, linked, at)
        addend = mcc.relocation_addend(code, at, kind)
        target = value - addend + origin
        if kind == 11 and not tls[0] <= target < tls[1]:
            return None
        if local is not None:
            expected = va + local
        elif name == "__ImageBase":
            expected = base
        elif name in known:
            expected = known[name]
        else:
            expected = result.setdefault(name, target)
        if target != expected:
            return None
    return result


def literals(code, references):
    start = 0
    for at, kind, _, _ in references:
        if at > start:
            yield start, code[start:at]
        start = at + (8 if kind == 1 else 4)
    if start < len(code):
        yield start, code[start:]


class Search:
    def __init__(self, image):
        self.image = image
        _, rva, virtual, raw, offset = image.section(".text")
        self.start = image.base + rva
        self.end = self.start + min(virtual, raw)
        self.delta = self.start - offset
        self.spans = sorted(piece for group in functions_of(image).values() for piece in group)
        self.starts = [start for start, _ in self.spans]

    def boundary(self, va, size):
        """Reject interior hits and prefixes. Chained code can have several consecutive unwind entries."""
        end = va + size
        i = bisect.bisect_left(self.starts, va)
        if i and self.spans[i - 1][1] > va:
            return False
        if i < len(self.spans) and self.starts[i] < end:
            pos = va
            while i < len(self.spans) and self.starts[i] == pos and pos < end:
                pos = self.spans[i][1]
                i += 1
            if pos != end:
                return False
        padding = -end % 16
        return self.image.data.startswith(b"\xcc" * padding, end - self.delta)

    def find(self, code, references, known, low=None, high=None):
        tls = mcc.tls_range(self.image) if any(r[1] == 11 for r in references) else None
        parts = sorted(literals(code, references), key=lambda p: -len(p[1]))
        if not parts:
            return
        first, needle = parts[0]
        data = self.image.data
        p = max(self.start, low or self.start) - self.delta + first
        last = min(self.end - len(code) + 1, high or self.end) - self.delta + first
        while (hit := data.find(needle, p, last + len(needle) - 1)) >= 0:
            p = hit + 1
            start = hit - first
            va = start + self.delta
            if va % 16 or not all(data.startswith(b, start + i) for i, b in parts[1:]):
                continue
            if not self.boundary(va, len(code)):
                continue
            refs = recover(code, references, data[start:start + len(code)], va, self.image.base, known, tls=tls)
            if refs is not None:
                yield va, refs


def proposals(search, obj, unit, known, mapped, bounds):
    rows = collections.defaultdict(set)
    for name, code, references in mcc.object_functions(obj):
        if name in mapped or name.startswith(("$", "__")):
            continue
        low, high = bounds
        if name in known:
            low, high = known[name], known[name] + 1
        hits = list(itertools.islice(search.find(code, references, known, low, high), 2))
        if len(hits) != 1:
            why = "ambiguous" if hits else "absent"
            print(f"{why:>10} {len(code):5} {name}", file=sys.stderr)
            continue
        va, refs = hits[0]
        rows[va].add((str(len(code)), unit, name))
        for symbol, target in refs.items():
            kind = "f" if search.start <= target < search.end else "d"
            rows[target].add(("-", kind, symbol))
    for address, entries in sorted(rows.items()):
        if len({name for _, _, name in entries}) > 1:
            print(f"conflict at {address:x}: {sorted(entries)}", file=sys.stderr)
            continue
        size, owner, name = max(entries)
        print(f"{address:x} {size:>4} {owner} {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("unit", help="path relative to the MCC source tree")
    parser.add_argument("--object", type=Path, help="use a trial object instead of compiling")
    parser.add_argument("--range", nargs=2, type=lambda s: int(s, 16), default=(None, None), metavar=("START", "END"))
    args = parser.parse_args()
    image = Image(mcc.DLL)
    if hashlib.sha256(image.data).hexdigest() != mcc.DIGEST:
        raise SystemExit(f"Unexpected SHA-256 for {mcc.DLL}")
    known, units = mcc.read_map(mcc.VERSION / "map.txt")
    mcc.BUILD.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=mcc.BUILD) as tmp:
        obj = args.object or Path(tmp) / "trial.obj"
        if not args.object:
            mcc.compile_unit(mcc.SOURCE / args.unit, obj, stdout=sys.stderr)
        proposals(Search(image), obj, args.unit, known, units.get(args.unit, {}), args.range)


if __name__ == "__main__":
    main()
