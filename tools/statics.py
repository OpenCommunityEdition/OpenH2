"""Find the static functions of a build whose linker map only lists public ones, as that of May 2003.

Without them the code of a static function counts as the end of the public one before it. In unoptimized code every function
begins with `push ebp; mov ebp, esp` at a multiple of 16, after the end of another function.

Try it on a build whose map has them: tools/statics.py --check -v symbols"""

import argparse
import bisect
import collections
import itertools
import re

from linker_map import Symbol

ALIGNMENT = 16
PROLOGUE = b"\x55\x8B\xEC"
FILL = b"\xCC"
SOURCE = re.compile(rb"\\source\\[\w\\]*?(\w+)\.c(?:pp)?\0")


def ends_function(code, low, high):
    """Whether these last bytes before a function can be the end of the one before it: padding, a return or a jump table,
    whose entries are addresses in that function."""
    return code[-1:] in (FILL, b"\xC3") or code[-3:-2] == b"\xC2" or low <= int.from_bytes(code[-4:], "little") < high


def find_statics(xbe, linker_map, ours):
    """Symbols named sub_ADDRESS for the functions of our libraries that the map lacks. `ours` tells which symbols are."""
    delta = xbe.pe_base - linker_map.base
    text = xbe.section(".text")
    code = xbe.read(text.va, text.end - text.va)
    known = {}
    for s in linker_map.symbols:
        if s.function and not s.label and text.va <= s.address + delta < text.end:
            if s.address + delta not in known or ours(s):
                known[s.address + delta] = s
    order = sorted(known)
    calls = collections.defaultdict(set)
    for m in re.finditer(rb"\xE8(?=(....))", code, re.DOTALL):
        target = text.va + m.start() + 5 + int.from_bytes(m[1], "little", signed=True)
        calls[target].add(text.va + m.start())

    runs = []
    for begin, end in zip(order, order[1:] + [text.end]):
        if not ours(known[begin]):
            continue
        run = [a for a in range((begin // ALIGNMENT + 1) * ALIGNMENT, end, ALIGNMENT)
               if (code[a - text.va:a - text.va + 3] == PROLOGUE or a in calls and code[a - text.va] != 0xCC)
               and ends_function(code[a - text.va - 4:a - text.va], begin, a)]
        if run:
            following = known.get(end)
            runs.append((run, known[begin], following if following and ours(following) else known[begin]))

    # Between two objects, the first functions belong to the one before and the last to the one after. Only its own object
    # calls a static function, and assertions name the source file.
    owner = {a: known[a].object for a in order}
    starts = sorted(order + [a for run, _, _ in runs for a in run])
    containing = lambda a: starts[bisect.bisect_right(starts, a) - 1]
    callers = {a: {containing(c) for c in calls.get(a, ())} for run, _, _ in runs for a in run}
    callees = collections.defaultdict(set)
    for a, places in callers.items():
        for c in places:
            callees[c].add(a)
    for run, before, after in runs:
        owner.update((a, before.object) for a in run) if before.object == after.object else None
    border = [(run, before, after) for run, before, after in runs if before.object != after.object]
    for _ in range(4):  # what is decided for one function helps with those it calls
        for run, before, after in border:
            votes = []
            for a in run:
                vote = collections.Counter(owner.get(o) for o in callers[a] | callees[a] if o not in run)
                end = starts[bisect.bisect_right(starts, a)] if a != starts[-1] else text.end
                for value in re.findall(rb"\x68(....)", code[a - text.va:end - text.va], re.DOTALL):
                    value = int.from_bytes(value, "little")
                    if any(s.va <= value < s.va + s.raw_size for s in xbe.sections):
                        section = next(s for s in xbe.sections if s.va <= value < s.va + s.raw_size)
                        m = SOURCE.search(xbe.read(value, min(120, section.va + section.raw_size - value)))
                        if m and b"\0" not in xbe.read(value, m.end() - 1):
                            vote[m[1].decode().lower() + ".obj"] += 3
                votes.append(vote)
            # The best place for the border: more votes for the first object before it, and for the second after it.
            sums = [0, *itertools.accumulate(v[before.object] - v[after.object] for v in votes)]
            split = max(range(len(run) + 1), key=lambda k: (sums[k], k))
            for i, a in enumerate(run):
                owner[a] = before.object if i < split else after.object

    found = []
    for run, before, after in runs:
        for a in run:
            s = before if owner[a] == before.object else after
            found.append(Symbol(s.segment, a - delta - s.address + s.offset, f"sub_{a:08X}", a - delta, True, False, True,
                                s.library, s.object))
    return found


def main():
    import bootstrap
    from linker_map import LinkerMap
    from xbe import load as load_executable
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", default="symbols")
    parser.add_argument("--check", action="store_true", required=True)
    args = parser.parse_args()
    bootstrap.select(args.version)
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
    xbe, linker_map = load_executable(bootstrap.executable(config)), LinkerMap(bootstrap.original(config, "map"))
    ours = lambda s: (s.library or "executable") in config["libraries"] and s.object.endswith(".obj")
    statics = {}
    for s in linker_map.symbols:
        if s.static and s.function and ours(s) and not s.label and not s.name.startswith("__"):
            statics.setdefault(s.address, set()).add(s.object)
    public = {s.address for s in linker_map.symbols if not s.static}
    statics = {a: o for a, o in statics.items() if a not in public}
    linker_map.symbols = [s for s in linker_map.symbols if not s.static]
    found = {s.address: s.object for s in find_statics(xbe, linker_map, ours)}
    print(f"{len(statics)} static functions, {len(statics.keys() & found.keys())} found, {len(found.keys() - statics.keys())} "
          f"that are none, {sum(o not in statics[a] for a, o in found.items() if a in statics)} in the wrong object")
    for a in sorted(statics.keys() - found.keys())[:5]:
        print(f"  missed 0x{a:08X} {statics[a]}")
    for a in sorted(found.keys() - statics.keys())[:5]:
        print(f"  no function 0x{a:08X}")


if __name__ == "__main__":
    import sys
    from pathlib import Path
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
    main()
