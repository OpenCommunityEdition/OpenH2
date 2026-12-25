#!/usr/bin/env python3
"""Split the original XBE into one relocatable object per translation unit.

delink (https://github.com/HaydnTrigg/delink) reads neither XBE nor .map files. This writes what
its `ida-split` command takes instead, without needing IDA:

  image.exe     the XBE's sections in a PE container
  delink.json   functions, names and relocations
  units.json    which symbols belong to which object, from the map's Lib:Object column

and then runs it. Call it through bootstrap.py, which supplies the paths.
"""

import argparse
import bisect
import collections
import json
import re
import struct
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import capstone

import folded
from coff import Coff
from linker_map import LinkerMap
from xbe import Xbe

HEX = re.compile(r"0x([0-9a-f]+)")
MEMORY = re.compile(r"\[([^\]]*)\]")
CHUNK = 1500
FILL = 0xCC
DIR32, REL32 = 6, 20
EXECUTABLE = "executable"
EXCEPT_LIST = "__except_list"  # absolute symbol, value 0: the compiler writes fs:[0] as fs:[__except_list]


RAW = re.compile(r"\S+\s*=\s*0x([0-9A-Fa-f]+)\s+\S+\s+size:0x([0-9A-Fa-f]+)\s+raw")
FROM = re.compile(r"\S+\s*=\s*0x([0-9A-Fa-f]+)\s+\S+\s+size:0x[0-9A-Fa-f]+\s+from:0x([0-9A-Fa-f]+)")
CONSTANT = re.compile(r"constant\s+0x([0-9A-Fa-f]+)\s+(\S+)")
OUTSIDE = re.compile(r"outside\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+(\S+)\s+([+-]0x[0-9A-Fa-f]+)(?:\s+in\s+(\S+))?")


def load_constants(path):
    """{(number, object)} for the lines `constant 0xNUMBER object.obj`: numbers in code that look like addresses."""
    if not path.exists():
        return set()
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return {(int(m[1], 16), m[2]) for m in map(CONSTANT.fullmatch, lines) if m}


def load_raw(path):
    """[(start, end)] of the variables marked `raw`: they hold no pointers, whatever their bytes look like."""
    if not path.exists():
        return []
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return sorted((int(m[1], 16), int(m[1], 16) + int(m[2], 16)) for m in map(RAW.fullmatch, lines) if m)


def load_first_indices(path):
    """{address: bytes} of the arrays marked `from:0xN`: code indexes them from a pointer up to N bytes before them."""
    if not path.exists():
        return {}
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return {int(m[1], 16): int(m[2], 16) for m in map(FROM.fullmatch, lines) if m}


def load_outside(path):
    """{(address, object, function): (variable, addend)} for the lines `outside 0xADDRESS object.obj variable +0xN`: a pointer
    to the end of an array, or before its start, that a loop compares with. When another variable starts there, `in function`
    at the end of the line says who means the array."""
    if not path.exists():
        return {}
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return {(int(m[1], 16), m[2], m[5]): (m[3], int(m[4], 16)) for m in map(OUTSIDE.fullmatch, lines) if m}


def load_extra_symbols(path):
    """Names the map lacks, and sizes: `name = 0xADDRESS object.obj [size:0xN]` per line, # comments."""
    extra = {}
    if not path.exists():
        return extra
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = line.split("#", 1)[0].strip()
        if not line or CONSTANT.fullmatch(line) or OUTSIDE.fullmatch(line):
            continue
        m = re.fullmatch(r"(\S+)\s*=\s*0x([0-9A-Fa-f]+)\s+(\S+)(?:\s+size:0x([0-9A-Fa-f]+))?(?:\s+raw|\s+from:0x[0-9A-Fa-f]+)?", line)
        if not m:
            raise SystemExit(f"{path}:{number}: expected `name = 0xADDRESS object.obj [size:0xN [raw | from:0xN]]`")
        extra[int(m[2], 16)] = (m[1], m[3], int(m[4], 16) if m[4] else None)
    return extra


def looks_like_constant(value):
    """Round numbers and byte masks (0x1000000, 0xFF00FF, ...), which fall in the image's address range."""
    return not value & 0xFFFF or all(b in (0x00, 0xFF) for b in value.to_bytes(4, "little"))


class Scanner:
    """Finds the absolute addresses in code. XBEs have no relocation table."""

    def __init__(self, low, high, exact, text_end, data_low, data_high, sized):
        self.sized, self.begins = sized, [a for a, _ in sized]
        self.low, self.high, self.exact = low, high, exact
        self.text_end, self.data_low, self.data_high = text_end, data_low, data_high
        self.cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

    def inside(self, value):
        """Whether an address lies in a variable of known size."""
        i = bisect.bisect_right(self.begins, value) - 1
        return i >= 0 and value < self.sized[i][1]

    def scan(self, va, code):
        """Returns [(address of the field, target)]."""
        found = []
        tables = set()  # of pointers, in the code after the function's instructions
        end = va + len(code)
        limit = end  # start of the jump tables MSVC puts after the code
        for address, size, mnemonic, operands in self.cs.disasm_lite(code, va):
            if address >= limit:
                break
            if "fs:[0]" in operands:
                found.append((address + size - 4, 0))
                continue
            if size < 5 or mnemonic[0] == "j" and "[" not in operands or mnemonic == "call" and "[" not in operands:
                continue
            memory = MEMORY.search(operands)
            for m in HEX.finditer(operands):
                value = int(m[1], 16)
                if not self.low <= value < self.high:
                    continue
                in_memory = memory is not None and memory.start() <= m.start() < memory.end()
                own_table = in_memory and va <= value < end
                if in_memory and not own_table and value < self.text_end:
                    continue  # an offset in a large structure or stack frame: code only reads its own tables in .text
                if not in_memory and value < self.data_low and looks_like_constant(value):
                    continue  # 0x40000 is the address of a function in Direct3D, but nobody takes it
                if own_table:
                    limit = min(limit, value)
                    if mnemonic[0] == "j":
                        tables.add(value)
                elif value not in self.exact and not in_memory and not self.inside(value):
                    # An immediate: the address of an unnamed static, or a number that looks like one.
                    if mnemonic not in ("push", "mov", "add") or not self.data_low <= value < self.data_high \
                            or value & 3 or looks_like_constant(value):
                        continue
                offset = code.find(struct.pack("<I", value), address - va + 1, address - va + size)
                if offset >= 0:
                    found.append((va + offset, value))
        # Jump tables: addresses inside the function. Byte index tables between them are left alone. Cases that __assume
        # rules out are 0.
        for table in sorted(tables | {limit}):
            while table + 4 <= end:
                value, = struct.unpack_from("<I", code, table - va)
                if not va <= value < end:
                    following = code[table - va:].lstrip(b"\0")
                    zeros = (end - table - len(following)) // 4 * 4
                    if value or not zeros or table + zeros + 4 > end or \
                            not va <= struct.unpack_from("<I", code, table + zeros - va)[0] < end:
                        break
                    table += zeros
                    continue
                found.append((table, value))
                table += 4
        return found


_scanner = None


def _init_scanner(*args):
    global _scanner
    _scanner = Scanner(*args)


def _scan(functions):
    return [hit for va, code in functions for hit in _scanner.scan(va, code)]


def string_size(name, data):
    """Exact size of a string literal, whose symbol says whether it is wide."""
    if name.startswith("??_C@_1"):
        for i in range(0, len(data) - 1, 2):
            if data[i:i + 2] == b"\0\0":
                return i + 2
    elif (i := data.find(b"\0")) >= 0:
        return i + 1
    return len(data)


def data_size(name, data):
    if name.startswith("??_C@"):
        return string_size(name, data)
    if m := re.fullmatch(r"__real@([0-9a-f]+)", name):
        return min(len(m[1]) // 2, len(data))
    return len(data)


class Splitter:
    def __init__(self, xbe, linker_map, extra, libraries, constants=(), raw=(), first=None, outside=None):
        self.constants, self.raw, self.first, self.outside = constants, list(raw), first or {}, outside or {}
        if xbe.pe_timestamp != linker_map.timestamp:
            raise SystemExit("The .map does not belong to this .xbe: their link timestamps differ")
        self.xbe = xbe
        self.delta = xbe.pe_base - linker_map.base
        self.extra = extra
        self.libraries = libraries
        self.symbols = [s for s in linker_map.symbols if s.segment]
        self.text = xbe.section(".text")
        self.rdata = xbe.section(".rdata")
        self.data = xbe.section(".data")
        self.names = {}  # address -> the name references use
        self.functions = {}  # address -> size
        self.sized = None  # [(begin, end, name, object)], see variable_at
        self.partly_read = {}  # address -> (name, size) of string literals with references into them
        self.collect()

    def ours(self, symbol):
        # objects that are linked without a library count as those of the library `executable`
        return (symbol.library or EXECUTABLE) in self.libraries and symbol.object.endswith(".obj")

    def collect(self):
        def preference(s):
            # Of several names for one address, references use an ordinary public game function.
            return (not self.ours(s), s.static, s.inline, s.name.startswith(("??_E", "??_G")), s.name.startswith("??_E"), s.name)

        by_address = collections.defaultdict(list)
        for s in self.symbols:
            if not s.label:
                by_address[s.address + self.delta].append(s)
        self.by_address = by_address
        for address, symbols in by_address.items():
            self.names[address] = min(symbols, key=preference).name
        for address, (name, _, _) in self.extra.items():
            self.names.setdefault(address, name)
        self.names[0] = EXCEPT_LIST

        # __ehhandler$name is `mov eax, table; jmp ___CxxFrameHandler`. tools/cl.py gives our tables the same names.
        for address, symbols in by_address.items():
            for s in symbols:
                if s.name.startswith("__ehhandler$") and self.xbe.read(address, 1) == b"\xB8":
                    table, = struct.unpack("<I", self.xbe.read(address + 1, 4))
                    self.names.setdefault(table, "__ehfuncinfo$" + s.name[len("__ehhandler$"):])

        # A function ends where the next symbol starts, labels of funclets included.
        starts = sorted({s.address + self.delta for s in self.symbols
                         if self.text.va <= s.address + self.delta < self.text.end})
        real = {a for a, ss in by_address.items() if any(s.function for s in ss)}
        for start, end in zip(starts, starts[1:] + [self.text.end]):
            if start in real:
                code = self.xbe.read(start, end - start)
                size = len(code.rstrip(bytes([FILL])))
                # After a last call that doesn't return the compiler puts an int3, the same byte as the padding.
                if 5 <= size < len(code) and code[size - 5] == 0xE8 \
                        and start + size + int.from_bytes(code[size - 4:size], "little", signed=True) in real:
                    size += 1
                if size:
                    self.functions[start] = size

        # The same for functions with __try: `push -1; push table; push ___except_handler3`.
        handler = next((a for a, name in self.names.items() if name == "__except_handler3"), None)
        if handler is not None:
            marker = b"\x68" + struct.pack("<I", handler)
            for start, size in self.functions.items():
                code = self.xbe.read(start, min(size, 32))
                at = code.find(marker)
                if at >= 5 and code[at - 5] == 0x68:
                    table, = struct.unpack_from("<I", code, at - 4)
                    self.names.setdefault(table, "__sehtable$" + self.names[start])

    def folded(self):
        """{name: the one that stands for it} of the functions and constants that share their contents with others."""
        addresses = collections.defaultdict(set)
        for address, symbols in self.by_address.items():
            constant = self.rdata.va <= address < self.rdata.end
            for s in symbols:
                if s.function or constant:
                    addresses[s.name].add(address)
        # A name with several addresses is that of static functions in several objects.
        aliases = {name: self.names[at] for name, (at, *more) in ((n, tuple(a)) for n, a in addresses.items())
                   if not more and self.names[at] != name}
        # Folded exception handlers share their table too, which got its name from one of them: see collect.
        for name, (at, *more) in ((n, tuple(a)) for n, a in addresses.items()):
            if name.startswith("__ehhandler$") and not more and self.xbe.read(at, 1) == b"\xB8":
                table = self.names.get(struct.unpack("<I", self.xbe.read(at + 1, 4))[0])
                own = "__ehfuncinfo$" + name[len("__ehhandler$"):]
                if table and table != own:
                    aliases[own] = table
        return aliases

    def relocations(self, jobs):
        low = self.text.va
        high = max(s.end for s in self.xbe.sections)
        exact = set(self.names)
        ordered = sorted(self.functions)
        chunks = [[(a, self.xbe.read(a, self.functions[a])) for a in ordered[i:i + CHUNK]]
                  for i in range(0, len(ordered), CHUNK)]
        sized = sorted((a, a + size) for a, (_, _, size) in self.extra.items() if size)
        relocs = {}
        with ProcessPoolExecutor(jobs, initializer=_init_scanner, 
                                 initargs=(low, high, exact, self.xbe.section(".text").end, self.rdata.va, self.data.end, sized)) as pool:
            for hits in pool.map(_scan, chunks):
                relocs.update(hits)
        by_object = collections.defaultdict(list)
        forced = set()
        for value, obj, _ in self.outside:
            by_object[obj].append(value)
        for start, size in self.functions.items():
            for value in {v for s in self.by_address[start] for v in by_object.get(s.object, ())}:
                code, at = self.xbe.read(start, size), -1
                while (at := code.find(struct.pack("<I", value), at + 1)) >= 0:
                    relocs[start + at] = value
                    forced.add(start + at)
        numbers = {n for n, _ in self.constants}
        for address in [a for a, target in relocs.items() if target in numbers]:
            owner = ordered[bisect.bisect_right(ordered, address) - 1]
            if any((relocs[address], s.object) in self.constants for s in self.by_address[owner]):
                del relocs[address]
        # Only its own object can refer to a static variable. Elsewhere it is a number that happens to be in its range.
        statics = [(a, a + size, obj) for a, (name, obj, size) in sorted(self.extra.items())
                   if size and name.startswith("_") and a not in self.by_address]
        begins = [a for a, _, _ in statics]
        for address, target in list(relocs.items()):
            i = bisect.bisect_right(begins, target) - 1
            if i >= 0 and target < statics[i][1] and address not in forced:
                owner = ordered[bisect.bisect_right(ordered, address) - 1]
                if all(s.object != statics[i][2] for s in self.by_address[owner]):
                    del relocs[address]

        # Pointers in data: aligned words holding exactly the address of something named, or an aligned one inside
        # a variable whose size is known from symbols.txt.
        inside = {a + i for a, (_, _, size) in self.extra.items() if size and a >= self.rdata.va
                  for i in range(0, size, 4)}
        targets = exact | inside
        skip = [(a, a + data_size(n, self.xbe.read(a, 0x1000))) for a, n in self.names.items()
                if n.startswith(("??_C@", "__real@")) and self.rdata.va <= a < self.rdata.end] + self.raw
        skip.sort()
        begins = [a for a, _ in skip]
        for section in (self.rdata, self.data):
            raw = self.xbe.read(section.va, section.raw_size & ~3)
            for i, (value,) in enumerate(struct.iter_unpack("<I", raw)):
                if low <= value < high and value in targets and \
                        not (value < self.rdata.va and looks_like_constant(value)):
                    address = section.va + i * 4
                    j = bisect.bisect_right(begins, address) - 1
                    if j < 0 or address >= skip[j][1]:
                        relocs[address] = value
        return relocs

    def before_arrays(self, relocs):
        """{address of a pointer: addend} for code that indexes a static array from more than 0: `array[i - 1]` compiles
        to a pointer that lies before the array. symbols.txt marks those arrays with `from:`. Turn such pointers to the
        array; delink writes them without the addend. Without an index in the instruction, they are another variable's."""
        result = {}
        for address, target in relocs.items():
            if target in self.extra:
                continue  # exactly at another variable of symbols.txt
            array = next((a for a, size in self.first.items() if a - size <= target < a), None)
            if array is not None:
                modrm, sib = self.xbe.read(address - 2, 2)
                if modrm & 0xC7 == 4 and sib & 7 == 5:  # [index * scale + pointer]
                    result[address] = target - array
        for address, addend in result.items():
            relocs[address] -= addend
        return result

    def variable_at(self, target):
        """(name, object, offset) of the variable of symbols.txt with a known size that an address lies in."""
        if self.sized is None:
            self.sized = sorted((a, a + size, name, obj) for a, (name, obj, size) in self.extra.items() if size)
        i = bisect.bisect_right(self.sized, target, key=lambda v: v[0]) - 1
        if i < 0 or target >= self.sized[i][1]:
            return None
        begin, _, name, obj = self.sized[i]
        return name, obj.removesuffix(".obj"), target - begin

    def name_unnamed(self, relocs):
        """The map leaves static variables out. Name the ones code refers to after their address."""
        sized = sorted((a, a + size) for a, (_, _, size) in self.extra.items() if size)
        begins = [a for a, _ in sized]
        strings = sorted(a for a, n in self.names.items() if n.startswith("??_C@"))
        named = 0
        for target in set(relocs.values()):
            section = self.xbe.section_at(target)
            if target in self.names or section is None or section.executable and section not in (self.rdata, self.data):
                continue
            j = bisect.bisect_right(begins, target) - 1
            if j >= 0 and target < sized[j][1]:
                continue  # inside something with a known size: delink writes it as name + offset
            j = bisect.bisect_right(strings, target) - 1
            if j >= 0 and target - strings[j] < 0x1000:
                # Copying a string literal to an array reads it four bytes at a time.
                name = self.names[strings[j]]
                size = string_size(name, self.xbe.read(strings[j], 0x1000))
                if target < strings[j] + size:
                    self.partly_read[strings[j]] = (name, size)
                    continue
            self.names[target] = f"data_{target:08X}"
            named += 1
        return named

    def units(self):
        units = collections.defaultdict(dict)
        data_addresses = sorted(a for a, ss in self.by_address.items()
                                if any(not s.function for s in ss) and self.rdata.va <= a < self.data.end)
        data_end = dict(zip(data_addresses, data_addresses[1:]))
        skipped = 0

        def add(unit, name, entry):
            if name in units[unit]:
                name = f"{name}@{entry['address']:08X}"
            units[unit][name] = entry

        for address, symbols in self.by_address.items():
            names = {s.name for s in symbols}
            for s in symbols:
                if not self.ours(s) or s.name.startswith("??_E") and "??_G" + s.name[4:] in names:
                    continue  # ??_E is only another name for ??_G in classes without array new
                scope = "static" if s.static else "global"
                unit = f"{s.library or EXECUTABLE}/{s.object}"
                if s.function:
                    if address in self.functions:
                        add(unit, s.name, {"address": address, "size": self.functions[address], "scope": scope})
                    else:
                        skipped += 1
                    continue
                section = self.rdata if address < self.rdata.end else self.data
                end = min(data_end.get(address, section.end), section.end)
                if section is self.data and address < section.raw_end:
                    end = min(end, section.raw_end)
                size = data_size(s.name, self.xbe.read(address, end - address))
                if size:
                    kind = ".rdata" if section is self.rdata else ".data" if address < section.raw_end else ".bss"
                    add(unit, s.name, {"address": address, "size": size, "scope": scope, "section": kind})
        for address, (name, obj, size) in self.extra.items():
            unit = next((u for u in units if u.endswith("/" + obj)), None)
            if unit is None and address in self.by_address:
                continue  # a variable of another library: the size is there for references into it
            if unit is None:
                raise SystemExit(f"symbols.txt: {name}: no object named {obj}")
            if size:
                kind = (".rdata" if address < self.rdata.end else
                        ".data" if address < self.data.raw_end else ".bss")
                if name in units[unit]:  # known from the map: only the size is new
                    units[unit][name]["size"] = size
                else:
                    add(unit, name, {"address": address, "size": size, "scope": "static", "section": kind})
        return units, skipped

    def model(self, relocs):
        segments = []

        def segment(name, start, end, kind, write=False, execute=False):
            segments.append({"name": name, "start": start, "end": end, "perm_r": True, "perm_w": write,
                             "perm_x": execute, "class": kind, "bitness": 32})

        segment(".text", self.text.va, self.text.end, "CODE", execute=True)
        segment(".rdata", self.rdata.va, self.rdata.end, "CONST")
        segment(".data", self.data.va, self.data.raw_end, "DATA", write=True)
        segment(".bss", self.data.raw_end, self.data.end, "BSS", write=True)
        public = {s.address + self.delta for s in self.symbols if not s.static}
        return {
            "delink_ida_version": 1,
            "meta": {"arch": "x86", "procname": "metapc", "bits": 32, "endian": "little",
                     "image_base": self.xbe.base, "min_ea": self.text.va, "max_ea": self.data.end,
                     "filetype": "PE", "input_file": "halo2symbols.xbe"},
            "segments": segments,
            "functions": [{"start": a, "end": a + size, "name": self.names[a], "thunk": False, "lib": False,
                           "static": a not in public, "public": a in public, "thunk_target": None}
                          for a, size in sorted(self.functions.items())] +
                         [{"start": a, "end": a + size, "name": name, "thunk": False, "lib": False,
                           "static": a not in public, "public": a in public, "thunk_target": None}
                          for a, name, size in sorted([(a, name, size) for a, (name, _, size) in self.extra.items() if size] +
                                                      [(a, *v) for a, v in self.partly_read.items()])],
            "names": [{"addr": a, "name": n, "public": a in public, "weak": False, "is_func": a in self.functions}
                      for a, n in sorted(self.names.items())],
            "relocations": [{"addr": a, "type": "OFF32", "size": 4, "target": t} for a, t in sorted(relocs.items())],
        }


def repair_jump_tables(path, repairs):
    """delink disassembles jump tables too, and an entry can start like a call or jump (E8, E9). Drop the
    REL32 relocations that overlap a pointer and put back the pointers' addends."""
    data = bytearray(path.read_bytes())
    coff = Coff(path)
    repaired = 0
    for index, section in enumerate(coff.sections):
        header = 20 + index * 40
        raw, relocs = struct.unpack_from("<2I", data, header + 20)
        pointers = {r[0] for r in section.relocations if r[2] == DIR32}
        dropped = set()
        for i, (offset, symbol, kind) in enumerate(section.relocations):
            overlapped = [offset + d for d in range(-3, 4) if offset + d in pointers]
            if kind != REL32 or not overlapped:
                continue
            owner = max((s for s in coff.symbols if s and s.section == index + 1 and s.value <= offset
                         and s.name in repairs), key=lambda s: s.value)
            for pointer in overlapped:
                struct.pack_into("<I", data, raw + pointer, repairs[owner.name](pointer - owner.value))
            dropped.add(i)
        if dropped:
            if section.flags & 0x01000000:
                raise RuntimeError(f"{path}: repairing a section with extended relocations is not supported")
            kept = [r for i, r in enumerate(section.relocations) if i not in dropped]
            for i, entry in enumerate(kept):
                struct.pack_into("<IIH", data, relocs + i * 10, *entry)
            struct.pack_into("<H", data, header + 32, len(kept))
            repaired += len(dropped)
    if repaired:
        path.write_bytes(data)
    return repaired


def write_addends(path, addends):
    """addends: {(function, offset in it): addend} of pointers delink wrote without one."""
    data = bytearray(path.read_bytes())
    coff = Coff(path)
    places = {(s.name, offset): addend for (name, offset), addend in addends.items()
              for s in coff.symbols if s and s.name == name and s.section > 0}
    if len(places) != len(addends):
        raise RuntimeError(f"{path}: a function to correct is missing")
    for s in coff.symbols:
        for (name, offset), addend in places.items():
            if s and s.name == name and s.section > 0:
                raw, = struct.unpack_from("<I", data, 20 + (s.section - 1) * 40 + 20)
                struct.pack_into("<i", data, raw + s.value + offset, addend)
    path.write_bytes(data)


def aim_at_variables(path, targets):
    """targets: {(function, offset in it): (variable, addend)}. delink takes an address up to 0x1000 before the object's own
    data for an index into that data, even inside another object's variable. Aim such pointers at the variable."""
    coff, data = Coff(path), bytearray(path.read_bytes())
    table, count = struct.unpack_from("<II", data, 8)
    strings = bytearray(data[table + count * 18:])
    symbols, indices = bytearray(data[table:table + count * 18]), {}
    for i, s in enumerate(coff.symbols):
        if s and s.section == 0:
            indices.setdefault(s.name, i)
    functions = {s.name: s for s in coff.symbols if s and s.section > 0}
    for (function, offset), (variable, addend) in targets.items():
        s = functions[function]
        header = 20 + (s.section - 1) * 40
        raw, relocations = struct.unpack_from("<II", data, header + 20)
        at = next((i for i, r in enumerate(coff.sections[s.section - 1].relocations) if r[0] == s.value + offset), None)
        if at is None:
            continue  # the same bytes, but no pointer
        if variable not in indices:
            indices[variable] = len(symbols) // 18
            symbols += struct.pack("<IIIhHBB", 0, len(strings), 0, 0, 0, 2, 0)
            strings += variable.encode() + b"\0"
        struct.pack_into("<I", data, relocations + at * 10 + 4, indices[variable])
        struct.pack_into("<i", data, raw + s.value + offset, addend)
    struct.pack_into("<I", strings, 0, len(strings))
    struct.pack_into("<I", data, 12, len(symbols) // 18)
    path.write_bytes(data[:table] + symbols + strings)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--xbe", type=Path, required=True)
    parser.add_argument("--map", type=Path, required=True)
    parser.add_argument("--symbols", type=Path, required=True, help="symbols.txt with hand-made names")
    parser.add_argument("--library", action="append", required=True, help="library to split (repeatable)")
    parser.add_argument("--delink", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True, help="directory for the intermediate files")
    parser.add_argument("--out", type=Path, required=True, help="directory for the objects")
    parser.add_argument("--jobs", type=int, default=None)
    parser.add_argument("--folded", action="store_true", help="the linker folded functions with the same code")
    parser.add_argument("--homes", type=Path, help="map of a version that is not folded, for the objects of static functions")
    args = parser.parse_args()

    xbe = Xbe(args.xbe)
    linker_map = LinkerMap(args.map)
    if args.homes:
        linker_map.correct_homes(LinkerMap(args.homes))
    splitter = Splitter(xbe, linker_map, load_extra_symbols(args.symbols), set(args.library),
                        load_constants(args.symbols), load_raw(args.symbols),
                        load_first_indices(args.symbols), load_outside(args.symbols))
    relocs = splitter.relocations(args.jobs)
    before = splitter.before_arrays(relocs)
    unnamed = splitter.name_unnamed(relocs)
    units, skipped = splitter.units()

    args.work.mkdir(parents=True, exist_ok=True)
    image, model, groups = args.work / "image.exe", args.work / "delink.json", args.work / "units.json"
    image.write_bytes(xbe.to_pe())
    model.write_text(json.dumps(splitter.model(relocs)))
    groups.write_text(json.dumps(units, indent=1, sort_keys=True))
    print(f"{len(units)} objects, {len(splitter.functions)} functions, {len(relocs)} absolute relocations, "
          f"{unnamed} unnamed data references, {skipped} symbols without code")

    args.out.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(args.delink), "ida-split", str(model), str(image), "-o", str(args.out),
                    "--idapro", str(groups)], check=True)

    aliases = splitter.folded() if args.folded else {}
    (args.work / "folded.json").write_text(json.dumps(aliases, indent=0, sort_keys=True))
    repaired = aimed = 0
    for unit, entries in units.items():
        tabled = {}
        for name, e in entries.items():
            if "section" not in e and any(e["address"] <= t < e["address"] + e["size"]
                                          for a in range(e["address"], e["address"] + e["size"])
                                          if (t := relocs.get(a)) is not None):
                # Entries point into the function itself, so an addend is an offset from its start.
                tabled[name] = lambda offset, base=e["address"]: relocs[base + offset] - base
        if tabled:
            repaired += repair_jump_tables(args.out / unit, tabled)
        addends = {(name, a - e["address"]): addend for name, e in entries.items() if "section" not in e
                   for a, addend in before.items() if e["address"] <= a < e["address"] + e["size"]}
        if addends:
            write_addends(args.out / unit, addends)
        own = sorted(e["address"] for e in entries.values() if e.get("section") == ".data")
        targets = {}
        for name, e in entries.items():
            if "section" in e:
                continue
            for a in range(e["address"], e["address"] + e["size"]):
                place = relocs.get(a), unit.split("/")[-1]
                outside = splitter.outside.get((*place, name)) or splitter.outside.get((*place, None))
                if outside:
                    targets[name, a - e["address"]] = outside
                    continue
                variable = splitter.variable_at(relocs[a]) if own and a in relocs and a not in before else None
                if variable and variable[1] + ".obj" != unit.split("/")[-1] and variable[2]:
                    i = bisect.bisect_right(own, relocs[a])
                    if i < len(own) and own[i] - relocs[a] <= 0x1000:
                        targets[name, a - e["address"]] = variable[0], variable[2]
        if targets:
            aim_at_variables(args.out / unit, targets)
            aimed += len(targets)
        folded.rewrite(args.out / unit, aliases)
    if aliases:
        print(f"{len(aliases)} names of folded functions")
    print(f"{aimed} pointers into variables just before an object's own data")
    print(f"{repaired} jump table entries repaired, {len(before)} pointers before arrays")


if __name__ == "__main__":
    sys.exit(main())
