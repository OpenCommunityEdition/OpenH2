#!/usr/bin/env python3
"""Survey a 64-bit Windows program that came without a map or PDB: halo2_release.dll of the Master Chief Collection.

    python tools/pe64_survey.py orig/BUILD/halo2_release.dll build/mcc_release
    python tools/pe64_survey.py ... --known orig/BUILD07/halo2.exe config/BUILD07/map.txt

It only reads, and writes tables (tab separated, addresses are virtual addresses) into the output folder:

  functions.tsv    start, end, number of pieces, source file (from the assertions, or - ), from .pdata with chained pieces joined
  assertions.tsv   function, address of the call, source file, line, text
  files.tsv        source file, functions with assertions in it, lowest and highest address
  classes.tsv      virtual table, class, number of entries (RTTI)
  candidates.tsv   function, name, shared assertions, assertions here, assertions there: only with --known. A candidate has the same assertion
                   texts in the same source file as a named function of the 32-bit program. It is a hint, not a proof
"""
import argparse
import collections
import re
import struct
from pathlib import Path

import capstone

SOURCE = re.compile(r"(?i)\.(cpp|c|inl|h)$")
WIDE = {"rcx": "rcx", "ecx": "rcx", "rdx": "rdx", "edx": "rdx", "r8": "r8", "r8d": "r8", "r9": "r9", "r9d": "r9"}


class Image:
    def __init__(self, path):
        self.data = data = Path(path).read_bytes()
        pe, = struct.unpack_from("<I", data, 60)
        count, = struct.unpack_from("<H", data, pe + 6)
        size, = struct.unpack_from("<H", data, pe + 20)
        optional = pe + 24
        self.wide = data[optional:optional + 2] == b"\x0b\x02"
        self.base, = struct.unpack_from("<Q" if self.wide else "<I", data, optional + (24 if self.wide else 28))
        self.directories = optional + (112 if self.wide else 96)
        self.sections = []
        for i in range(count):
            at = optional + size + 40 * i
            virtual, address, raw, offset = struct.unpack_from("<4I", data, at + 8)
            self.sections.append((data[at:at + 8].rstrip(b"\0").decode("latin1"), address, virtual, raw, offset))

    def offset(self, rva):
        for _, address, _, raw, offset in self.sections:
            if address <= rva < address + raw:
                return offset + rva - address
        return None

    def section(self, name):
        return next(s for s in self.sections if s[0] == name)

    def text(self, va):
        at = self.offset(va - self.base)
        if at is None:
            return None
        end = self.data.find(b"\0", at, at + 2000)
        value = self.data[at:end]
        return value.decode("latin1") if end > at + 1 and all(32 <= c < 127 or c in (9, 10, 13) for c in value) else None


def functions_of(image):
    """{start: [(begin, end), ...]}: the pieces of every function, from .pdata."""
    rva, size = struct.unpack_from("<II", image.data, image.directories + 8 * 3)
    at, parts = image.offset(rva), []
    for i in range(size // 12):
        begin, end, unwind = struct.unpack_from("<3I", image.data, at + 12 * i)
        if begin:
            parts.append((begin, end, unwind))
    found = collections.defaultdict(list)
    for begin, end, unwind in parts:
        first, seen = begin, 0
        while seen < 32:  # UNW_FLAG_CHAININFO: this piece belongs to the function of another entry
            info = image.offset(unwind)
            if info is None or not image.data[info] >> 3 & 4:
                break
            codes = image.data[info + 2]
            first, _, unwind = struct.unpack_from("<3I", image.data, info + 4 + 2 * (codes + (codes & 1)))
            seen += 1
        found[image.base + first].append((image.base + begin, image.base + end))
    return {start: sorted(pieces) for start, pieces in sorted(found.items())}


def short(path):
    """The path below source/, in small letters with /."""
    path = path.replace("\\", "/").lower()
    for mark in ("/original/source/", "/main/source/", "/source/"):
        if mark in path:
            return path.split(mark, 1)[1]
    return path.lstrip("./")


def source_path(text):
    return SOURCE.search(text) and re.search(r"[\\/]", text) and len(text) < 200 and "(" not in text


def assertions_64(image, functions, source_paths=None):
    """Optionally collect all direct references to source files, including calls without an assertion line."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.skipdata = True
    rip = re.compile(r"\[rip ([+-]) (0x[0-9a-f]+|\d+)\]")
    for start, pieces in functions.items():
        for begin, end in pieces:
            at, known = image.offset(begin - image.base), {}
            for address, size, mnemonic, operands in md.disasm_lite(image.data[at:at + end - begin], begin):
                if mnemonic == "call":
                    texts = [v for v in known.values() if isinstance(v, str)]
                    files = [t for t in texts if source_path(t)]
                    lines = [v for r, v in known.items() if isinstance(v, int) and r in ("r8", "r9") and 0 < v < 30000]
                    if files and lines:
                        yield start, address, files[0], lines[0], next((t for t in texts if t != files[0]), "")
                    known = {}
                    continue
                target = operands.split(",", 1)[0]
                if target not in WIDE and (source_paths is None or mnemonic != "lea"):
                    continue
                source = operands.split(",", 1)[1].strip() if "," in operands else ""
                if target in WIDE:
                    known.pop(WIDE[target], None)
                if mnemonic == "lea" and (m := rip.search(source)):
                    if text := image.text(address + size + (1 if m[1] == "+" else -1) * int(m[2], 0)):
                        if target in WIDE:
                            known[WIDE[target]] = text
                        if source_paths is not None and source_path(text):
                            source_paths.setdefault(start, set()).add(text)
                elif mnemonic == "mov" and re.fullmatch(r"0x[0-9a-f]+|\d+", source):
                    known[WIDE[target]] = int(source, 0)


def assertions_32(image, starts):
    """The same for the 32-bit program: `push flag; push line; push file; push text; call`."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.skipdata = True
    _, address, virtual, raw, _ = image.section(".text")
    limit = image.base + address + min(virtual, raw)
    starts = sorted(s for s in starts if image.base + address <= s < limit)
    for start, end in zip(starts, starts[1:] + [limit]):
        at, pushed = image.offset(start - image.base), []
        for where, _, mnemonic, operands in md.disasm_lite(image.data[at:at + end - start], start):
            if mnemonic == "push" and re.fullmatch(r"0x[0-9a-f]+|\d+", operands):
                pushed.append(int(operands, 0))
            elif mnemonic == "call":
                if len(pushed) >= 3:
                    file, text = image.text(pushed[-2]), image.text(pushed[-1])
                    if file and text and SOURCE.search(file):
                        yield start, where, file, pushed[-3], text
                pushed = []


def classes_of(image):
    """(virtual table, class, entries), through the complete object locators of the RTTI."""
    data, base = image.data, image.base
    names = {}
    for m in re.finditer(rb"\.\?A[UV][\x21-\x7e]+\0", data):
        for _, address, _, raw, offset in image.sections:
            if offset <= m.start() < offset + raw:
                names[address + m.start() - offset - 16] = m[0][:-1].decode("latin1")
    _, address, _, raw, offset = image.section(".rdata")
    text = image.section(".text")
    locators = {}
    for at in range(offset, offset + raw - 24, 4):
        signature, _, _, kind, _, own = struct.unpack_from("<6I", data, at)
        if signature == 1 and kind in names and own == address + at - offset:
            locators[base + own] = names[kind]
    for at in range(offset, offset + raw - 8, 8):
        value, = struct.unpack_from("<Q", data, at)
        if value in locators:
            entries, slot = 0, at + 8
            while slot < offset + raw and text[1] <= struct.unpack_from("<Q", data, slot)[0] - base < text[1] + text[2]:
                entries, slot = entries + 1, slot + 8
            yield base + address + at + 8 - offset, locators[value], entries


def key(file, text):
    return short(file), re.sub(r"\s+", "", text)


def candidates(ours, theirs, names):
    """Pair functions by their assertions. Rare texts count more; a pair must be the best one for both sides."""
    here, there = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
    for start, _, file, _, text in ours:
        here[start][key(file, text)] += 1
    for start, _, file, _, text in theirs:
        there[start][key(file, text)] += 1
    users = collections.defaultdict(set)
    for start, found in there.items():
        for k in found:
            users[k].add(start)
    weight = {k: 1 / len(v) for k, v in users.items()}
    score = collections.defaultdict(dict)
    for start, found in here.items():
        for k in found:
            for other in users.get(k, ()):
                score[start][other] = score[start].get(other, 0) + weight[k]
    back = collections.defaultdict(dict)
    for start, others in score.items():
        for other, value in others.items():
            back[other][start] = value
    best = lambda table: [k for k, v in table.items() if v == max(table.values())]
    for start, others in sorted(score.items()):
        top = best(others)
        if len(top) == 1 and best(back[top[0]]) == [start] and top[0] in names:
            shared = len(set(here[start]) & set(there[top[0]]))
            yield start, names[top[0]], shared, len(here[start]), len(there[top[0]])


def write(path, rows):
    rows = list(rows)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        for row in rows:
            f.write("\t".join(f"{c:x}" if isinstance(c, int) and i in row_hex else re.sub(r"[\t\r\n]", " ", str(c))
                              for row_hex in [HEX.get(path.name, ())] for i, c in enumerate(row)) + "\n")
    print(f"{path.name}: {len(rows)}")


HEX = {"functions.tsv": (0, 1), "assertions.tsv": (0, 1), "files.tsv": (2, 3), "classes.tsv": (0,), "candidates.tsv": (0,)}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--known", type=Path, nargs=2, metavar=("EXE", "MAP"), help="a 32-bit program and its map.txt")
    args = parser.parse_args()
    image = Image(args.image)
    if not image.wide:
        raise SystemExit(f"{args.image} is not a 64-bit program")
    args.out.mkdir(parents=True, exist_ok=True)
    functions = functions_of(image)
    found = list(assertions_64(image, functions))
    homes = collections.defaultdict(collections.Counter)
    for start, _, file, _, _ in found:
        if file.lower().endswith((".cpp", ".c")):
            homes[start][short(file)] += 1
    home = {start: c.most_common(1)[0][0] for start, c in homes.items()}
    write(args.out / "functions.tsv", ((s, max(e for _, e in p), len(p), home.get(s, "-")) for s, p in functions.items()))
    write(args.out / "assertions.tsv", ((s, a, short(f), n, t) for s, a, f, n, t in found))
    files = collections.defaultdict(set)
    for start, file in home.items():
        files[file].add(start)
    write(args.out / "files.tsv", ((f, len(s), min(s), max(s)) for f, s in sorted(files.items())))
    write(args.out / "classes.tsv", classes_of(image))
    if args.known:
        other, names = Image(args.known[0]), {}
        for line in args.known[1].read_text(encoding="utf-8").splitlines():
            word = line.split("#")[0].split()
            if len(word) == 5 and re.fullmatch("[0-9a-f]{8}", word[0]) and word[1][0] == "f":
                names.setdefault(int(word[0], 16), word[4])
        write(args.out / "candidates.tsv", candidates(found, list(assertions_32(other, names)), names))


if __name__ == "__main__":
    main()
