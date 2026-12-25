#!/usr/bin/env python3
"""Show in which order the compiler puts local variables on the stack.

cl 13.10 without optimization does not use the order of declaration: it sorts locals by a hash of their *names*.
Only names in the same hash bucket fall back to declaration order. So when a function matches except for its
[ebp-N] offsets, a variable has the wrong name (or two are declared the wrong way round).

  tools/slots.py result t2                    prints the names from [ebp-4] downwards
  tools/slots.py result t2,t_squared,tt,cube  tries every combination of alternatives; groups are separated by spaces

  tools/slots.py --fit left ? right           names from tools/local_names.txt that sort where the ? is
  tools/slots.py --fit ? count ? result       several at once

Variables of an inner { } scope are sorted among themselves only.
Order here means nearness to ebp: the first name printed has the smallest offset.
"""

import itertools
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]

import bootstrap  # noqa: E402
import match  # noqa: E402
from coff import Coff  # noqa: E402


def orders(sets):
    """For each list of names, the list sorted by stack slot."""
    import os
    os.chdir(ROOT)
    with tempfile.TemporaryDirectory(dir="build") as temp:
        source, output = Path(temp) / "slots.cpp", Path(temp) / "slots.obj"
        source.write_text("".join(
            f"void f{k}(void)\n{{\n" + "".join(f"\tlong {n};\n" for n in names) +
            "".join(f"\t{n} = {1000 + i};\n" for i, n in enumerate(names)) + "}\n" for k, names in enumerate(sets)))
        if not match.build(source, output, "game"):
            raise SystemExit(1)
        coff = Coff(output)
    result = [None] * len(sets)
    for s in coff.symbols:
        if s and s.section > 0 and (m := re.match(r"\?f(\d+)@@", s.name)):
            code, names = coff.sections[s.section - 1].data, sets[int(m[1])]
            offsets = {}
            for w in re.finditer(rb"\xc7(?:\x45(.)|\x85(....))(....)", code, re.S):
                offset = -int.from_bytes(w[1] or w[2], "little", signed=True)
                offsets[names[int.from_bytes(w[3], "little") - 1000]] = offset
            result[int(m[1])] = sorted(offsets, key=offsets.get)
    return result


def buckets(names):
    """{name: rank}; names with the same rank are ordered by declaration, later ones nearer to ebp."""
    a, b = orders([names, names[::-1]])
    rank, result, group = 0, {}, set()
    position = {n: i for i, n in enumerate(b)}
    for i, name in enumerate(a):
        # Reversing the declarations only permutes names within a bucket.
        group.add(name)
        result[name] = rank
        if max(position[n] for n in group) == i and len(group) == i + 1 - sum(1 for n in result if result[n] < rank):
            rank, group = rank + 1, set()
    return result


def fit(pattern):
    words = (ROOT / "tools/local_names.txt").read_text().split()
    known = [w for w in pattern if w != "?"]
    rank = buckets(list(dict.fromkeys(known + words)))
    print("ranks: " + " ".join(f"{w}={rank[w]}" for w in known))
    for i, w in enumerate(pattern):
        if w != "?":
            continue
        low = next((rank[p] for p in reversed(pattern[:i]) if p != "?"), -1)
        high = next((rank[p] for p in pattern[i + 1:] if p != "?"), 10 ** 9)
        good = [n for n in words if low <= rank[n] <= high and n not in known]
        print(f"? {i + 1}: " + " ".join(good[:150]))


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return
    if sys.argv[1] == "--fit":
        fit(sys.argv[2:])
        return
    groups = [a.split(",") for a in sys.argv[1:]]
    sets = [list(c) for c in itertools.islice(itertools.product(*groups), 4000) if len(set(c)) == len(c)]
    for names, order in zip(sets, orders(sets)):
        wanted = " <- in the order given" if order == names and len(sets) > 1 else ""
        print(" ".join(order) + wanted)


if __name__ == "__main__":
    main()
