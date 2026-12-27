#!/usr/bin/env python3
"""Rebuild the linker map of programs that came without one: the Windows programs of September 27 2004.

    python tools/rebuild_map.py            all of them, after `ninja`
    python tools/rebuild_map.py -n         only tell what would change

Run it again when more source matches: every function that does proves the names of what it calls and reads. It rewrites
config/<version>/map.txt, which says what its columns mean. How a name is found:

  code    A compiled function is in the program byte for byte, but for addresses. Those must agree with what is known: a name has
          one address, and a string or a constant must have the right contents.
  ref     The addresses in such a function tell where the functions and variables are that it uses.
  text    Its assertions name the same files and lines as ours (halo07 only).
  place   Between two proven functions of an object lie as many unknown ones as the source has there, and the code is alike.
          `# maybe` marks a likeness without that. It is right in nine of ten cases, so it is not used as a name.
  none    The functions of one program are looked for in the others, too: unknown ones have the same name in all of them.
  hand    Entered by a person. The tool never changes these lines.

Measured on tool, sapien and guerilla of May 2003, whose maps we have, with a third of the functions only as another compiler makes
them: of the names from code 99.9 % were right, of those from references 99.8 %, of those by place 99 %.

The initializers of variables, which the linker puts behind everything else, are left out unless they have a name. So is the code of
libraries that are not ours. It takes some minutes and 10 GB of memory.
"""

import argparse
import bisect
import collections
import difflib
import functools
import multiprocessing
import os
import re
import struct
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import capstone
from capstone import x86

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import bootstrap  # noqa: E402
from coff import Coff  # noqa: E402
from linker_map import REBUILT  # noqa: E402
from xbe import load as load_executable  # noqa: E402

HEADER = REBUILT + """: {title} came without a map.
# ADDRESS KIND EVIDENCE LIBRARY:OBJECT NAME. Kinds: f function, d data, with s static.
# Evidence: code   the code is that of our source, down to everything it calls and reads
#           ref    proven code calls or reads it under this name
#           text   the same assertions, with file and line
#           place  similar code at the place between two proven functions where the source has it
#           hand   entered by a person: the tool leaves these lines alone. With library:- as object: code of a library, not ours
#           none   not known: the name is that of the first program that has the function and its address there
# Which object an unproven function belongs to comes from the file name in its assertions, or else from its neighbours.
timestamp {timestamp:08x}
base {base:08x}
"""
START = 32                 # bytes at the start of a function that are looked up
SURE = 40                  # bytes that are no addresses: enough to know a function without anything else
LIBRARY_GAP = 120          # so many functions in a row that no object of ours has are those of a library
DIR32, REL32 = 6, 20
PADDING = b"\xCC\x90"
# The files of a program itself have a path from the folder of their project, .\import_text.cpp. So have those of Havok, all named hk...
# Halo 2 Vista: ..\\math\\real_math.cpp.
ASSERTION = re.compile(rb"(?:[cC]?:?\\halo2\\source\\|(?<![.\\])(?:\.\.\\)+(?![\w\\]*\bhk)|(?<=\0)\.\\(?![\w\\]*\bhk))([\w\\.\-]+\.(?:cpp|c))\0")

decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
decoder.detail = True
Pool = functools.partial(ProcessPoolExecutor, mp_context=multiprocessing.get_context("spawn" if os.name == "nt" else "fork"))

# A key is (object, name) for a static symbol and ("", name) for a public one. "blam:" as object: only known by its address in blam.
Template = collections.namedtuple("Template", "key object index code references")
Reference = collections.namedtuple("Reference", "offset type target addend content")
Result = collections.namedtuple("Result", "where sources sizes references ambiguous")


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def i32(data, offset):
    return struct.unpack_from("<i", data, offset)[0]


def real(key):
    return ":" not in key[0]


def fields(code, address):
    """[(offset, whether it is relative)] of the 4 byte numbers in code."""
    result = []
    for i in decoder.disasm(code, address):
        at = i.address - address
        if i.imm_offset and i.imm_size == 4:
            result.append((at + i.imm_offset, i.group(x86.X86_GRP_CALL) or i.group(x86.X86_GRP_JUMP)))
        if i.disp_offset and i.disp_size == 4:
            result.append((at + i.disp_offset, False))
    return result


class Program:
    def __init__(self, name, path):
        self.name, self.xbe = name, load_executable(path)
        text = self.xbe.section(".text")
        self.base = text.va
        self.code = code = self.xbe.read(text.va, min(text.vsize, text.raw_size))
        self.low, self.high = self.xbe.base, max(s.end for s in self.xbe.sections)
        self.data = [(s.va, self.xbe.read(s.va, min(s.vsize, s.raw_size))) for s in self.xbe.sections if s.name in (".rdata", ".data")]
        self.unwinding = self.unwinding_code()
        # The tables of switches, jmp [reg*4+table] and movzx reg, byte [reg+table]: often aligned like a function
        self.tables = {u32(m[1] or m[2], 0) - self.base for m in re.finditer(rb"(?=\xFF\x24[\x85\x8D\x95\x9D\xAD\xB5\xBD](....)|"
                                                                               rb"\x0F\xB6[\x80-\x83\x85-\x8B\x8D-\x93\x95-\x9B\x9D-\x9F\xA0-\xBF](....))", code, re.DOTALL)} if name == "halo07" else set()
        pointers = set(self.pointers())
        self.called = {i.start() + 5 + i32(code, i.start() + 1) for i in re.finditer(rb"\xE8", code[:-5])} | pointers
        aligned = {at for at in self.called if 0 <= at < len(code) and not at & 15}
        aligned |= {at for at in range(16, len(code), 16) if code[at - 1] in PADDING}
        self.set_starts({at for at in aligned if self.closed(at)})
        # The files of interface/ are optimized for size: their functions are not aligned. Only believe real calls there.
        while True:
            targets = collections.Counter(int(operand, 16) - self.base for at in self.starts for _, _, mnemonic, operand in
                                          decoder.disasm_lite(code[at:self.end[at]], self.base + at)
                                          if mnemonic == "call" and operand.startswith("0x"))
            new = {at for at in targets.keys() | pointers if 0 <= at < len(code) and at not in self.end and
                   (self.closed(at) or at in targets and (targets[at] > 1 or not at & 15) and at not in self.unwinding)}
            if not new:
                break
            self.set_starts({*self.starts, *new})

    def pointers(self):
        """Positions of functions in tables. Text of 16 bit characters and the tables of exceptions look like pointers, too: one that
        is not aligned needs another next to it, or a function that begins like one."""
        for _, data in self.data:
            values = [v - self.base for v, in struct.iter_unpack("<I", data[:len(data) & ~3])]
            inside = lambda i: 0 <= i < len(values) and 0 <= values[i] < len(self.code) and self.closed(values[i])
            for i, at in enumerate(values):
                if 0 <= at < len(self.code) and (not at & 15 or inside(i) and (
                        inside(i - 1) or inside(i + 1) or self.code[at:at + 3] == b"\x55\x8B\xEC")):
                    yield at

    def extent(self, start, limit):
        """Where the code ends that can be reached from start, tables of jumps included, and whether it leaves for code before it."""
        code, base, ends, todo, seen, back, tables = self.code, self.base, start, [start], set(), False, []
        while todo:
            at = todo.pop()
            if at in seen or not start <= at < limit:
                continue
            for address, size, mnemonic, operands in decoder.disasm_lite(code[at:limit], at):
                if address in seen:
                    break
                seen.add(address)
                ends = max(ends, address + size)
                if mnemonic[0] == "j" or mnemonic.startswith("loop"):
                    if operands.startswith("0x"):
                        target = int(operands, 16)
                        todo.append(target)
                        back |= target < start and target not in self.end
                    elif table := re.search(r"\*4 \+ (0x[0-9a-f]+)\]", operands):
                        place = int(table[1], 16) - base
                        while 0 <= place < len(code) - 4 and start <= u32(code, place) - base < limit:
                            todo.append(u32(code, place) - base)
                            place += 4
                            ends = max(ends, place) if start <= place <= limit else ends
                    if mnemonic == "jmp":
                        break
                elif mnemonic in ("ret", "retf") or mnemonic == "int3" and code[address + 1] in PADDING:  # behind a failed assertion it goes on
                    break
                elif table := re.search(r"byte ptr \[e\w\w \+ (0x[0-9a-f]+)\]", operands):
                    tables.append(int(table[1], 16) - base)
        for place in sorted(tables):  # the bytes that choose from such a table
            if ends <= place < min(limit, ends + 8):
                ends = place
                while ends < limit and code[ends] < 60:
                    ends += 1
        return ends, back

    def hidden_starts(self):
        """Functions that nothing calls or only a pointer names: what lies behind the last code that a function can reach. Those of
        interface/ are optimized for size and not aligned."""
        blocks = collections.Counter(at >> 14 for at in self.starts if at & 15)
        unaligned = {b for b, n in blocks.items() if n >= 20}
        targets = {u32(self.code, m.start() + 1) - self.base for m in re.finditer(rb"\xB8....\xC3", self.code, re.DOTALL)}  # behind a catch
        new = set()
        for start in self.starts:
            limit, at = self.end[start], start
            while True:
                at, _ = self.extent(at, limit)
                while at < limit and self.code[at] in PADDING:
                    at += 1
                if limit - at < 3 or at & 15 and at >> 14 not in unaligned or at in targets:
                    break
                ends, back = self.extent(at, limit)
                last = self.code[at:ends]
                if back or not last or 0x58 <= last[0] < 0x60 or not (last[-1] == 0xC3 or last[-3:-2] == b"\xC2" or last[-5:-4] == b"\xE9" or last[-2:-1] == b"\xEB" or
                                            last[-6:-4] == b"\xFF\x25" or last[-5:-4] == b"\xE8" or last[-1] == 0xCC or last[-3:-1] == b"\xFF\x60" or last[-2:-1] == b"\xFF"):
                    break
                new.add(at)
        return new

    def unwinding_code(self):
        """The range of the handlers of exceptions, `mov eax, table; jmp ___CxxFrameHandler`, with the code that destroys objects
        between them. The splitter finds the handlers by itself."""
        handlers = collections.defaultdict(list)
        for m in re.finditer(rb"\xB8....\xE9", self.code[:-4], re.DOTALL):
            handlers[m.start() + 10 + i32(self.code, m.start() + 6)].append(m.start())
        places = max(handlers.values(), key=len, default=[])
        return range(places[0] - 0x40, places[-1] + 10) if len(places) >= 20 else range(0)

    def set_starts(self, starts):
        self.starts = sorted(set(starts) - self.tables)
        self.end = dict(zip(self.starts, self.starts[1:] + [len(self.code)]))

    def closed(self, at):
        """Whether a function can begin here: the one before it ends with a return, a jump, a jump table or a call that does not return,
        and then padding. An int3 also follows the call of a failed assertion, `jmp +1; int3`."""
        code = self.code
        if at == 0:
            return True
        if at in self.unwinding or code[at] in PADDING:
            return False
        end = at
        while end and code[end - 1] in PADDING:
            end -= 1
        for stop in (at, end) if end != at else (at,):  # the last byte of a jump or a table can look like padding
            if stop < 5:
                continue
            target = stop + i32(code, stop - 4)
            if code[stop - 1] == 0xC3 or code[stop - 3] == 0xC2 and code[stop - 1] == 0 or \
                    code[stop - 5] == 0xE9 and 0 <= target < len(code) or code[stop - 2] == 0xEB and code[stop - 1] >= 0x80 or \
                    code[stop - 3:stop - 1] == b"\xFF\x60" or code[stop - 2] == 0xFF and code[stop - 1] & 0xF8 == 0xE0 or \
                    (not at & 15 or code[at:at + 3] == b"\x55\x8B\xEC") and (self.base <= u32(code, stop - 4) < self.base + len(code) or code[stop - 6:stop - 4] == b"\xFF\x25" or
                                     end != at and code[stop - 5] == 0xE8 and 0 <= target < len(code)):
                return True
        return False

    def add_starts(self, result):
        """Where proven functions end others begin, and what they call begins there."""
        ends = {result.where[key] - self.base + size for key, size in result.sizes.items()}
        new = {at for at in ends if at < len(self.code) and self.code[at] not in PADDING}
        new |= {v - self.base for k, v in result.references.items() if real(k) and 0 <= v - self.base < len(self.code) and self.closed(v - self.base)}
        self.set_starts({*self.starts, *new})

    def drop_false_starts(self, known):
        """An int3 can also stand inside a function. What nothing calls is no start if the code before it jumps beyond it."""
        kept = []
        for at in self.starts:
            limit = self.base + at
            if kept and limit not in known and at not in self.called:
                if any(i.group(x86.X86_GRP_JUMP) and i.operands[0].type == x86.X86_OP_IMM
                       and (limit <= i.operands[0].imm < limit + 0x4000 and i.operands[0].imm - self.base not in self.end or
                            limit - 1 <= i.operands[0].imm <= limit and self.code[at - 1] == 0xCC)  # to or behind an assertion's int3
                       for i in decoder.disasm(self.code[kept[-1]:at], self.base + kept[-1])):
                    continue
            kept.append(at)
        self.set_starts(kept)

    def function(self, at):
        return self.code[at:self.end[at]].rstrip(PADDING)

    def is_start(self, address):
        return address - self.base in self.end

    def normal(self, code, address, size):
        """The start of a function with everything zeroed that can be an address."""
        result = bytearray(code)
        for at, relative in fields(code, address):
            if at + 4 > len(result):
                result[at:] = bytes(len(result) - at)
            elif relative and not 0 <= at + 4 + i32(result, at) < size or not relative and self.low <= u32(result, at) < self.high:
                result[at:at + 4] = bytes(4)
        return bytes(result)


def read_object(path):
    """The functions of a compiled file."""
    coff, name, result = Coff(path), Path(path).stem.lower(), []
    by_section = collections.defaultdict(list)
    for s in coff.symbols:
        if s and s.section > 0 and s.type == 0x20 and not s.name.startswith("$") and \
                not coff.sections[s.section - 1].name.startswith(".text$x"):
            by_section[s.section].append(s)
    for number, symbols in sorted(by_section.items()):
        section = coff.sections[number - 1]
        limits = sorted({s.value for s in symbols}) + [section.size]
        for symbol in sorted(symbols, key=lambda s: s.value):
            code = bytes(section.data[symbol.value:limits[bisect.bisect_right(limits, symbol.value)]]).rstrip(PADDING)
            references = []
            for offset, index, kind in section.relocations:
                if not symbol.value <= offset < symbol.value + len(code):
                    continue
                s, content = coff.symbols[index], None
                if s.name.startswith("$L") or s.section == number and (s.name == symbol.name or s.type != 0x20 or s.name.startswith("$")):
                    target = "self", s.value - symbol.value
                elif s.name.startswith((".", "$S")):  # only means something in this object
                    target = f"{name}:", f"{s.name}#{s.section}"
                else:
                    target = name if s.storage == 3 else "", s.name
                    if s.section > 0 and s.name.startswith(("??_C@", "__real@")):
                        content = bytes(coff.sections[s.section - 1].data)
                references.append(Reference(offset - symbol.value, kind, target, i32(section.data, offset), content))
            if code:
                result.append(Template((name if symbol.storage == 3 else "", symbol.name), name, len(result), code, references))
    return result


def as_templates(program, result):
    """The functions of a program, to find them in the others."""
    names = {address: key for key, address in [*result.references.items(), *result.where.items()]}
    templates, own = [], program.name + ":"
    for at in program.starts:
        address, code = program.base + at, program.function(at)
        if not 12 <= len(code) < 60000:
            continue
        references = []
        for offset, relative in fields(code, address):
            value = u32(code, offset)
            if relative:
                target = address + offset + 4 + i32(code, offset) & 0xFFFFFFFF
                if not address <= target < address + len(code):
                    references.append(Reference(offset, REL32, names.get(target, (own, f"sub_{target:08x}")), 0, None))
            elif address <= value < address + len(code):
                references.append(Reference(offset, DIR32, ("self", value - address), 0, None))
            elif program.low <= value < program.high:
                references.append(Reference(offset, DIR32, names.get(value, (own, f"data_{value:08x}")), 0, None))
        key = names.get(address, (own, f"sub_{address:08x}"))
        templates.append(Template(key, result.sources.get(key, ""), at, code, references))
    return templates


def find(program, templates):
    """{key: {position: [(template, [(target, address)])]}}: where the code of the templates is."""
    code, found = program.code, collections.defaultdict(dict)
    lengths = {min(START, len(t.code)) for t in templates}
    index = {n: collections.defaultdict(list) for n in lengths}
    for at in program.starts:
        start = program.normal(code[at:at + START + 16], program.base + at, program.end[at] - at)
        for n in lengths:
            index[n][start[:n]].append(at)
    for t in templates:
        n, blank = min(START, len(t.code)), bytearray(t.code)
        for r in t.references:
            blank[r.offset:r.offset + 4] = bytes(4)
        for at in index[n].get(program.normal(bytes(blank[:START + 16]), 0x10, len(t.code))[:n], ()):
            targets = compare(program, t, at)
            if targets is not None:
                found[t.key].setdefault(at, []).append((t, targets))
    return found


def compare(program, template, at):
    """[(target, address)] if the function at this position is the template, else None."""
    code, end, position, targets = program.code, at + len(template.code), 0, []
    returns = template.code[-1] == 0xC3 or template.code[-3:-2] == b"\xC2"
    if end > len(code) or end < len(code) and end not in program.end and code[end] not in PADDING and not returns:
        return None
    for r in template.references:
        if code[at + position:at + r.offset] != template.code[position:r.offset]:
            return None
        position = r.offset + 4
    if code[at + position:end] != template.code[position:]:
        return None
    for r in template.references:
        value = u32(code, at + r.offset)
        if r.type == REL32:
            value += program.base + at + r.offset + 4
        value = value - r.addend & 0xFFFFFFFF
        if r.target[0] == "self":
            if r.type == DIR32 and value != program.base + at + r.target[1]:
                return None
        elif r.target[1] == "__except_list":
            if value:
                return None
        elif not program.low <= value < program.high or r.content is not None and program.xbe.read(value, len(r.content)) != r.content:
            return None
        else:
            targets.append((r.target, value))
    return targets


def assertions(code, text_at):
    """The assertions of a function, as (text, file, line): push line; push file; push text. text_at(offset) reads the string whose
    address stands there."""
    found = collections.Counter()
    for m in re.finditer(rb"(?=(?:\x68(....)|\x6A(.))\x68....\x68....(?:\xE8|\x89|\x8D|\x88|\xC6|\xC7|\x8B))", code, re.DOTALL):
        line = u32(m[1], 0) if m[1] else m[2][0]
        at = m.start() + (5 if m[1] else 2)
        file, text = text_at(at + 1), text_at(at + 6)
        if file and text and file.lower().endswith((b".cpp", b".h", b".inl")) and 0 < line < 100000:
            found[text, file.lower().replace(b"/", b"\\").rpartition(b"\\")[2], line] += 1
    return found


def by_assertions(program, templates):
    """{key: address} of the functions that hold the same assertions, which name file and line. Inlined functions bring theirs along,
    so it is the most alike pair that counts, and only when nothing else comes near."""
    def string(address):
        if program.low <= address < program.high:
            for va, data in program.data:
                if va <= address < va + len(data):
                    end = data.find(b"\0", address - va, address - va + 600)
                    return data[address - va:end] if end > 0 else None
    theirs = {}
    for at in program.starts:
        code = program.function(at)
        if len(code) < 200000:
            theirs[at] = assertions(code, lambda offset: string(u32(code, offset)))
    ours, uses = {}, collections.defaultdict(set)
    for t in templates:
        if t.key in ours:
            continue
        contents = {r.offset: r.content.rstrip(b"\0") for r in t.references if r.content}
        ours[t.key] = assertions(t.code, contents.get)
    for at, found in theirs.items():
        for a in found:
            uses[a].add(at)
    pairs = collections.defaultdict(dict)
    for key, found in ours.items():
        for at in set().union(*(uses.get(a, ()) for a in found if len(uses.get(a, ())) <= 40)):
            alike = sum((found & theirs[at]).values()) / sum((found | theirs[at]).values())
            pairs[key][at] = pairs[at, None][key] = alike
    result = {}
    for key, places in pairs.items():
        if isinstance(key[0], int) or not places:
            continue
        ranked = sorted(places.items(), key=lambda p: -p[1])
        (at, alike), back = ranked[0], sorted(pairs[ranked[0][0], None].items(), key=lambda p: -p[1])
        if alike >= .5 and back[0][0] == key and (len(ranked) < 2 or ranked[1][1] < alike - .1) and (len(back) < 2 or back[1][1] < alike - .1):
            result[key] = program.base + at
    return result


def solve(program, templates, known):
    """Gives names to addresses until nothing new follows. `known`: {key: (address, votes)} from the last map."""
    pending = find(program, templates)
    where, sources, sizes, votes = {}, {}, {}, collections.defaultdict(collections.Counter)
    for key, (address, weight) in known.items():
        votes[key][address] += weight

    def best(key):
        ranked = votes[key].most_common(2) if key in votes else ()
        return ranked[0][0] if ranked and (len(ranked) == 1 or ranked[0][1] > 2 * ranked[1][1]) else None

    progress = True
    while progress:
        progress = False
        for key, places in list(pending.items()):
            fitting = {}
            for at, candidates in places.items():
                for template, targets in candidates:
                    places_known = [(where.get(k) or best(k), v) for k, v in targets]
                    if all(a is None or a == v for a, v in places_known):
                        rank = sum(a is not None for a, _ in places_known), len(template.code) - 4 * len(template.references)
                        if at not in fitting or rank > fitting[at][0]:
                            fitting[at] = rank, template, targets
            hint = best(key)
            if hint is not None:
                fitting = {hint - program.base: fitting[hint - program.base]} if hint - program.base in fitting else {}
            if len(fitting) != 1:
                continue
            (at, ((agreeing, weight), template, targets)), = fitting.items()
            if weight >= SURE or hint is not None or agreeing >= 2 or weight >= 12 and any(r.content for r in template.references):
                where[key], sources[key], progress = program.base + at, template.object, True
                del pending[key]
                if weight >= SURE:
                    sizes[key] = len(template.code)
                for target, address in targets:
                    votes[target][address] += 1
    # What only the last map says is no reference: assemble() keeps those names with the evidence they had.
    alone = {key for key, (address, weight) in known.items() if votes[key].total() == weight}
    references = {key: best(key) for key in votes if key not in where and key not in alone and best(key) is not None}
    return Result(where, sources, sizes, references, {key: list(places) for key, places in pending.items()})


def shape(code, address, names):
    """What a function looks like whatever its registers: its mnemonics, and what it calls, reads and compares with."""
    mnemonics, used = [], collections.Counter()
    for _, _, mnemonic, operands in decoder.disasm_lite(code, address):
        mnemonics.append(mnemonic)
        for number in re.findall(r"0x[0-9a-f]+", operands):
            value = int(number, 16)
            if value in names:
                used[names[value]] += 1
            elif 64 < value < 0x400000 and "[" not in operands and mnemonic[0] != "j" and mnemonic != "call":
                used[value] += 1
    return mnemonics, used


def template_shape(template):
    code, names, address = bytearray(template.code), {}, 0x7000
    for i, r in enumerate(template.references):
        value = address + r.target[1] if r.target[0] == "self" else 0x30000000 + i * 0x1000
        if r.target[0] != "self":
            names[value] = r.target
        struct.pack_into("<I", code, r.offset, (value - (address + r.offset + 4) if r.type == REL32 else value) & 0xFFFFFFFF)
    return shape(bytes(code), address, names)


def likeness(a, b):
    (first, uses), (second, others) = a, b
    if not first or not second or min(len(first), len(second)) < .3 * max(len(first), len(second)):
        return 0
    common = sum((collections.Counter(first) & collections.Counter(second)).values()) / max(len(first), len(second))
    order = difflib.SequenceMatcher(None, first[:400], second[:400], autojunk=False).ratio()
    every = sum((uses | others).values())
    return .35 * order + .15 * common + .5 * sum((uses & others).values()) / every if every else .6 * order + .2 * common


def rising(points):
    """The longest chain of (index, address) in which both rise."""
    tails, chosen, before = [], [], []
    for j, (_, address) in enumerate(points):
        at = bisect.bisect_left(tails, address)
        tails[at:at + 1], chosen[at:at + 1] = [address], [j]
        before.append(chosen[at - 1] if at else None)
    chain, j = [], chosen[-1] if chosen else None
    while j is not None:
        chain.append(points[j])
        j = before[j]
    return chain[::-1]


def by_place(program, templates, addresses):
    """[(key, address, whether as many are missing as there are, likeness)] for the functions between proven neighbours."""
    base, first, objects = program.base, {}, collections.defaultdict(dict)
    for t in templates:
        first.setdefault(t.key, t)
        objects[t.object].setdefault(t.key, t.index)
    names = {}
    for key, address in addresses.items():
        names.setdefault(address, key)
    result = []
    for functions in objects.values():
        order = sorted(functions, key=functions.get)
        chain = rising([(i, addresses[k]) for i, k in enumerate(order) if k in addresses and program.is_start(addresses[k])])
        for (i, low), (j, high) in zip(chain, chain[1:]):
            missing = [k for k in order[i + 1:j] if k not in addresses]
            free = [at for at in program.starts[bisect.bisect_right(program.starts, low - base):bisect.bisect_left(program.starts, high - base)]
                    if base + at not in names]
            if not missing or not free or len(free) > 60 or len(missing) > 200:
                continue
            ours = [template_shape(first[k]) for k in missing]
            theirs = [shape(program.function(at), base + at, names) for at in free]
            alike = [[likeness(a, b) for b in theirs] for a in ours]
            best = [[0.0] * (len(free) + 1) for _ in range(len(missing) + 1)]
            for x in range(len(missing)):
                for y in range(len(free)):
                    best[x + 1][y + 1] = max(best[x][y + 1], best[x + 1][y], best[x][y] + (alike[x][y] if alike[x][y] >= .45 else -1))
            x, y = len(missing), len(free)
            while x and y:
                if best[x][y] == best[x - 1][y]:
                    x -= 1
                elif best[x][y] == best[x][y - 1]:
                    y -= 1
                else:
                    x, y = x - 1, y - 1
                    result.append((missing[x], base + free[y], len(missing) == len(free), alike[x][y]))
    return result


def asserted_files(program):
    """{address of a function: the object of the file its assertions name}."""
    files = {va + m.start(): m[1].decode().replace("\\", "/") for va, data in program.data for m in ASSERTION.finditer(data)
             if not (va + m.start()) & 3 or not data[m.start() - 1]}  # what precedes such a text can be a number
    result = {}
    for at in program.starts:
        code = program.function(at)
        for offset, relative in fields(code, program.base + at) if len(code) < 60000 else ():
            if not relative and u32(code, offset) in files:
                result[program.base + at] = Path(files[u32(code, offset)]).stem.lower()
                break
    return result


def spread(program, sure):
    """{address: object} for all functions of ours, from those whose object is known. The linker keeps an object together."""
    order = [program.base + at for at in program.starts]
    places = [i for i, address in enumerate(order) if address in sure]
    result = {order[i]: sure[order[i]] for i in places}
    for i, j in zip(places, places[1:]):
        if j - i <= LIBRARY_GAP:
            for address in order[i + 1:j]:
                result[address] = sure[order[i]]
    return result


def assemble(arguments):
    """(program, lines, summary) of a new map."""
    program, templates, result, old, libraries, ranks, asserting = arguments
    everywhere = {**result.references, **result.where}
    program.drop_false_starts(set(everywhere.values()))
    program.set_starts({*program.starts, *(address - program.base for address, kind, evidence, _, _ in old
                                           if evidence == "hand" and kind[0] == "f" and 0 <= address - program.base < len(program.code))})
    program.set_starts(at for at in program.starts if program.base + at not in program.no_functions)
    kept = []
    for at in program.starts:  # a jump table behind the function that uses it looks like another function: its first word points into it
        if not (kept and at + 4 <= len(program.code) and program.base + kept[-1] < u32(program.code, at) < program.base + at):
            kept.append(at)
    program.set_starts(kept)
    homes = collections.defaultdict(set)
    for t in templates:
        homes[t.key].add(t.object)
    homes_of = lambda key: {key[0]} if key[0] else homes.get(key, set())
    names = collections.defaultdict(dict)  # address -> {key: evidence}
    for evidence, keys in ("code", result.where), ("ref", result.references):
        for key, address in keys.items():
            if real(key) and program.is_start(address):
                names[address].setdefault(key, evidence)
    named = {key for keys in names.values() for key in keys}
    for key, address in asserting.items():
        if address not in names and key not in named and program.is_start(address):
            names[address][key] = "text"
    folded = sum(program.function(at) == b"\xC3" for at in program.starts) < 100  # empty functions: otherwise each has its own
    objects_of_old = {}
    foreign = {address for address, kind, evidence, home, _ in old if evidence == "hand" and home == "library:-"}  # a person says so
    for address, kind, evidence, home, name in old:
        if kind[0] == "f" and program.is_start(address):
            obj = home.rpartition(":")[2].removesuffix(".obj")
            if obj != "-" or address not in objects_of_old:  # library:- beside another line: a further name that none of our objects defines
                objects_of_old[address] = obj
            key = obj if kind.endswith("s") else "", name
            if evidence == "hand":  # more than one: the linker folded equal functions
                names[address] = {k: e for k, e in names[address].items() if e == "hand" or e == "code" and folded} | {key: evidence}
            elif evidence in ("code", "ref", "place", "text") and key not in everywhere and "hand" not in names[address].values() and \
                    not (evidence == "place" and names[address]):
                names[address][key] = evidence
    for address, keys in names.items():  # a name that none of our objects defines any more, such as one with an older number of its scope
        defined = {k: e for k, e in keys.items() if k in homes or e == "hand" or k[1][0] != "?"}
        if program.name == "halo07" and any(k in homes for k in defined) and address not in foreign:
            names[address] = defined
    asserted = asserted_files(program)
    if program.name == "halo07":  # a file that nobody has written yet stays with its neighbour: otherwise nobody would count it
        asserted = {a: o for a, o in asserted.items() if o in libraries}
    after = program.base + program.unwinding.stop if program.unwinding else program.high

    def objects():
        sure = {a: o for a, o in objects_of_old.items() if o in libraries}
        for address, keys in names.items():
            known = {o for k in keys for o in homes_of(k)}
            if len(known) == 1 and known <= libraries.keys():
                sure[address], = known
        homes_found = spread(program, sure | asserted)
        # Behind the handlers of exceptions lie the initializers of variables, a few of each object: only those with a name are sure.
        return {a: o for a, o in homes_found.items() if (not after <= a or a in sure) and a not in foreign}

    # Short functions that several places could have: the one in the right object.
    homes_now, claims = objects(), collections.defaultdict(list)
    for key, places in result.ambiguous.items():
        fitting = [program.base + at for at in places if homes_now.get(program.base + at) in homes_of(key)]
        if real(key) and len(fitting) == 1 and fitting[0] not in names:
            claims[fitting[0]].append(key)
    for address, keys in claims.items():
        if len(keys) == 1:
            names[address][keys[0]] = "code"
    maybe = {}
    for key, address, even, alike in by_place(program, templates, {k: a for a, keys in names.items() for k in keys}):
        if address not in names and asserted.get(address) in homes_of(key) | {None}:
            if even and alike >= .7:
                names[address][key] = "place"
            elif alike >= .6:
                maybe[address] = key[1]

    homes_now, lines, count = objects(), [], collections.Counter()
    others = {}
    for key, address in everywhere.items():
        if not real(key) and key[1].startswith("sub_") and ranks[key[0][:-1]] < ranks[program.name]:
            others[address] = min(others.get(address, key), key, key=lambda k: ranks[k[0][:-1]])
    library = lambda obj: f"{libraries.get(obj, 'blamlibWin32Tag_Debug')}:{obj}.obj"
    ours = False
    for address in (program.base + at for at in program.starts):
        if address in names:
            home = homes_now.get(address)
            count[min(names[address].values(), key=["hand", "code", "ref", "text", "place"].index)] += home is not None
            for key, evidence in names[address].items():
                own = key[0] if key[0] in libraries else home  # a static function that was folded with one of another program's
                lines.append((address, "fs" if key[0] else "f", evidence, library(own) if home else "library:-", key[1], ""))
        elif address in homes_now:
            count["none"] += 1
            owner, name = others.get(address, (program.name + ":", f"sub_{address:08x}"))
            lines.append((address, "f", "none", library(homes_now[address]), f"{owner[:-1]}_{name}", maybe.get(address, "")))
        elif ours:  # where our last function ends
            lines.append((address, "f", "none", "library:-", f"{program.name}_sub_{address:08x}", ""))
        ours = address in homes_now
    end, data = program.base + len(program.code), {}
    for address, kind, evidence, home, name in old:
        if kind[0] == "d":
            data[name if kind == "d" else (address, name)] = address, kind, evidence, home if kind == "ds" else "-:-", name, ""
    for key, address in result.references.items():
        if real(key) and not program.base <= address < end and data.get(key[1], (0, 0, ""))[2] != "hand":
            data[key[1] if not key[0] else (address, key[1])] = address, "ds" if key[0] else "d", "ref", "-:-", key[1], ""
    scope = lambda name: re.sub(r"@\?[0-9A-P]+@\?\?", "@?_@??", name)  # the number changes with the macros before it
    newest = {(address, scope(key[1])) for key, address in result.references.items() if real(key)}
    lines += [row for row in data.values() if row[2] == "hand" or (row[0], scope(row[4])) not in newest or
              any(result.references.get(key) == row[0] for key in (("", row[4]), *((o, row[4]) for o in libraries)))]
    unlisted = sorted(set(asserted.values()) - libraries.keys())
    summary = f"{program.name}: {sum(count.values())} functions: " + ", ".join(f"{n} {e}" for e, n in count.most_common())
    return program, sorted(set(lines)), summary + (f"\n  not in objects.json: {', '.join(unlisted)}" if unlisted else "")


def read_map(path):
    if not path.exists():
        return []
    rows = (line.split("#", 1)[0].split() for line in path.read_text(encoding="utf-8").splitlines())
    return [(int(row[0], 16), *row[1:]) for row in rows if len(row) == 5]


def first_round(arguments):
    """The program, which can have more starts now, and what is known of it."""
    program, templates, known = arguments
    program.add_starts(solve(program, templates, known))
    if program.name == "halo07":
        hidden = program.hidden_starts()
        hidden |= {address - program.base for address, _ in known.values() if 0 < address - program.base < len(program.code) and
                   program.closed(address - program.base)}  # what has a name already
        program.called |= hidden  # no false starts
        program.set_starts({*program.starts, *hidden})
    # The source of halo07 is that of the finished tools: file and line of an assertion are the same.
    asserting = by_assertions(program, templates) if program.name == "halo07" else {}
    known.update({key: (address, 2) for key, address in asserting.items() if key not in known})
    return program, solve(program, templates, known), asserting


def second_round(arguments):
    return solve(*arguments)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-n", "--dry-run", action="store_true", help="only print the result")
    parser.add_argument("--objects", type=Path, action="append", default=[], help="more compiled objects to look for (repeatable)")
    args = parser.parse_args()
    os.chdir(ROOT)
    programs, templates, old, libraries, titles, paths = [], [], [], [], [], []
    for version in bootstrap.versions():
        bootstrap.select(version)
        config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
        if "map" in config["sha256"] or not bootstrap.executable(config).exists():
            continue
        if config.get("compiler") == "14.00.50727.762" and version != "halo07":
            continue  # the maps of the unoptimized tools of Halo 2 Vista were made in another way, see docs/vista_2007.md
        programs.append(Program(version, bootstrap.executable(config)))
        titles.append(config["title"])
        paths.append(bootstrap.original(config, "map"))
        listed = Path(paths[-1]).with_name("not_functions.txt")  # addresses that are no functions, found by a person
        programs[-1].no_functions = {int(line, 16) for line in listed.read_text().splitlines() if line and line[0] != "#"} if listed.exists() else set()
        old.append(read_map(paths[-1]))
        units = bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json")
        libraries.append({Path(target).stem.lower(): target.split("/")[0] for entry in units.values() for target in entry["objects"].values()})
        new = ROOT / "../h2v/libs.json"  # sources that objects.json lacks because no function of theirs is in the map yet
        if version == "halo07" and new.exists():
            libraries[-1] = {o: target.split("/")[0] for o, target in bootstrap.load_json(new).items()} | libraries[-1]
        files = [p for folder in (bootstrap.OBJECT_DIR, *args.objects) for p in sorted(folder.glob("**/*.obj"))]
        if not files:
            raise SystemExit(f"{version} is not built yet: run ninja first")
        with Pool() as pool:
            templates.append([t for found in pool.map(read_object, files, chunksize=8) for t in found])
    if not programs:
        raise SystemExit("No original files of a program without a map")
    ranks = {p.name: i for i, p in enumerate(programs)}
    known = [{(home.rpartition(":")[2].removesuffix(".obj") if kind.endswith("s") and kind[0] == "f" else "", name):
              (address, 1000 if evidence == "hand" else 1)
              for address, kind, evidence, home, name in rows if evidence != "none" and kind != "ds"} for rows in old]
    with Pool(len(programs)) as pool:
        programs, results, asserting = zip(*pool.map(first_round, zip(programs, templates, known)))
        for i, found in enumerate(asserting):
            known[i].update({key: (address, 2) for key, address in found.items() if key not in known[i]})
        across = [as_templates(p, r) for p, r in zip(programs, results)]
        more = [templates[i] + [t for j, other in enumerate(across) if j != i for t in other] for i in range(len(programs))]
        results = list(pool.map(second_round, zip(programs, more, known)))
        work = zip(programs, templates, results, old, libraries, [ranks] * len(programs), asserting)
        for title, path, rows, (program, lines, summary) in zip(titles, paths, old, pool.map(assemble, work)):
            print(summary)
            before = {(address, name) for address, kind, evidence, _, name in rows if evidence != "none" and kind[0] == "f"}
            after = {(address, name) for address, kind, evidence, _, name, _ in lines if evidence != "none" and kind[0] == "f"}
            print(f"  {len(after - before)} new names, {len(before - after)} gone")
            for address, name in sorted(before - after)[:20]:
                print(f"    {address:08x} no longer {name}")
            if not args.dry_run:
                text = HEADER.format(title=title, timestamp=program.xbe.pe_timestamp, base=program.xbe.base)
                text += "".join(f"{a:08x} {kind} {evidence} {home} {name}" + (f"  # maybe {hint}" if hint else "") + "\n"
                                for a, kind, evidence, home, name, hint in lines)
                path.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
