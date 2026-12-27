#!/usr/bin/env python3
"""Look up structures, enums, functions and local variables in a .pdb of Visual C++ 7, which llvm-pdbutil cannot read.

  tools/read_pdb.py halo.pdb type particle_datum        structures, unions and enums with this name (or a pattern: 'particle_*')
  tools/read_pdb.py halo.pdb function particle_new      parameters and local variables with their types
  tools/read_pdb.py halo.pdb file particles.c           the functions of a source file, in order

The file is not part of the repository. That of the Halo PC trial 01.00.00.0578 is a good reference for the May 2003 build."""

import argparse
import fnmatch
import struct
import sys

BASE = {0x03: "void", 0x10: "char", 0x20: "unsigned char", 0x68: "char", 0x69: "unsigned char", 0x70: "char", 0x71: "wchar_t",
        0x11: "short", 0x21: "unsigned short", 0x72: "short", 0x73: "unsigned short", 0x12: "long", 0x22: "unsigned long",
        0x74: "int", 0x75: "unsigned int", 0x13: "__int64", 0x23: "unsigned __int64", 0x76: "__int64", 0x77: "unsigned __int64",
        0x40: "float", 0x41: "double", 0x42: "long double", 0x30: "bool", 0x08: "HRESULT", 0x00: "..."}
STRUCTS = {0x1004: "class", 0x1005: "struct", 0x1504: "class", 0x1505: "struct"}
UNIONS, ENUMS = (0x1006, 0x1506), (0x1007, 0x1507)
PROCEDURES = (0x100A, 0x100B, 0x110F, 0x1110)
LOCALS = {0x1006: 8, 0x110B: 8, 0x1001: 6, 0x1106: 6}  # kind: where the name begins


class Pdb:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        if not self.data.startswith(b"Microsoft C/C++ MSF 7.00"):
            raise SystemExit(f"{path} is no .pdb of Visual C++ 7 or later")
        self.block, _, _, size, _, table = struct.unpack_from("<6I", self.data, 32)
        pages = struct.unpack_from(f"<{self.pages(size)}I", self.data, table * self.block)
        directory = b"".join(self.data[p * self.block:(p + 1) * self.block] for p in pages)[:size]
        count, = struct.unpack_from("<I", directory)
        sizes = struct.unpack_from(f"<{count}I", directory, 4)
        at, self.streams = 4 + 4 * count, []
        for n in sizes:
            n = 0 if n == 0xFFFFFFFF else n
            self.streams.append((n, struct.unpack_from(f"<{self.pages(n)}I", directory, at)))
            at += 4 * self.pages(n)
        self.read_types()

    def pages(self, size):
        return (size + self.block - 1) // self.block

    def stream(self, index):
        size, pages = self.streams[index]
        return b"".join(self.data[p * self.block:(p + 1) * self.block] for p in pages)[:size]

    def read_types(self):
        data = self.stream(2)
        _, header, self.first, last, _ = struct.unpack_from("<5I", data)
        self.types, at = [], header
        for _ in range(last - self.first):
            size, = struct.unpack_from("<H", data, at)
            self.types.append(data[at + 2:at + 2 + size])
            at += 2 + size
        self.named = {}
        for i, t in enumerate(self.types):
            kind, = struct.unpack_from("<H", t)
            if kind in STRUCTS or kind in UNIONS or kind in ENUMS:
                name, forward = self.head(t)[0], struct.unpack_from("<H", t, 4)[0] & 0x80
                if not forward:
                    self.named.setdefault(name, []).append(i + self.first)

    @staticmethod
    def number(t, at):
        value, = struct.unpack_from("<H", t, at)
        if value < 0x8000:
            return value, at + 2
        form = {0x8000: "<b", 0x8001: "<h", 0x8002: "<H", 0x8003: "<i", 0x8004: "<I", 0x8009: "<q", 0x800A: "<Q"}[value]
        return struct.unpack_from(form, t, at + 2)[0], at + 2 + struct.calcsize(form)

    @staticmethod
    def string(t, at, prefixed):
        """A name: with its length in front in older records, else with a 0 at the end."""
        if prefixed:
            return t[at + 1:at + 1 + t[at]].decode("latin1"), at + 1 + t[at]
        end = t.index(b"\0", at)
        return t[at:end].decode("latin1"), end + 1

    def head(self, t):
        """Name, size and field list of a structure, union or enum."""
        kind, = struct.unpack_from("<H", t)
        old = kind < 0x1500
        if kind in ENUMS:
            return self.string(t, 14, old)[0], None, struct.unpack_from("<I", t, 10)[0]
        size, at = self.number(t, 18 if kind in STRUCTS else 10)
        return self.string(t, at, old)[0], size, struct.unpack_from("<I", t, 6)[0]

    def fields(self, index):
        """[(name, type, offset)] and, for enums, [(name, None, value)]."""
        result = []
        while index:
            t, at, index = self.types[index - self.first], 2, 0
            while at < len(t):
                if t[at] >= 0xF0:
                    at += t[at] & 15
                    continue
                kind, = struct.unpack_from("<H", t, at)
                old = kind < 0x1500
                if kind in (0x1405, 0x150D):  # member
                    type_, = struct.unpack_from("<I", t, at + 4)
                    offset, at = self.number(t, at + 8)
                    name, at = self.string(t, at, old)
                    result.append((name, type_, offset))
                elif kind in (0x0403, 0x1502):  # enumerator
                    value, at = self.number(t, at + 4)
                    name, at = self.string(t, at, kind == 0x0403)
                    result.append((name, None, value))
                elif kind == 0x1404:  # continued elsewhere
                    index, = struct.unpack_from("<I", t, at + 4)
                    at += 8
                elif kind in (0x1400,):  # base class
                    type_, = struct.unpack_from("<I", t, at + 4)
                    offset, at = self.number(t, at + 8)
                    result.append(("(base)", type_, offset))
                elif kind in (0x1406, 0x150E, 0x1407, 0x150F, 0x1408, 0x1510):  # static member, methods, nested type
                    _, at = self.string(t, at + 8, old)
                elif kind in (0x140B, 0x1511):  # one method
                    virtual = (struct.unpack_from("<H", t, at + 2)[0] >> 2 & 7) in (4, 6)
                    _, at = self.string(t, at + (12 if virtual else 8), old)
                elif kind == 0x1409:  # virtual function table
                    at += 8
                else:
                    break
        return result

    def declare(self, index, name=""):
        """A declaration in C of a variable with this type."""
        if index < self.first:
            base = BASE.get(index & 0xFF, f"type_{index:X}")
            return f"{base} {'*' if index & 0x700 else ''}{name}".strip()
        t = self.types[index - self.first]
        kind, = struct.unpack_from("<H", t)
        if kind == 0x1002:  # pointer
            to, attributes = struct.unpack_from("<2I", t, 2)
            inner = ("&" if attributes >> 5 & 7 == 1 else "*") + name
            function = to >= self.first and struct.unpack_from("<H", self.types[to - self.first])[0] in (0x1008, 0x1009, 0x1003, 0x1503)
            return self.declare(to, f"({inner})" if function else inner)
        if kind == 0x1001:  # const, volatile
            to, attributes = struct.unpack_from("<IH", t, 2)
            return self.declare(to, " ".join([w for bit, w in ((1, "const"), (2, "volatile")) if attributes & bit] + [name]).strip())
        if kind in (0x1003, 0x1503):  # array
            element, = struct.unpack_from("<I", t, 2)
            size, _ = self.number(t, 10)
            one = self.size(element)
            return self.declare(element, f"{name}[{size // one if one else size}]")
        if kind == 0x1205:  # bit field
            to, length, position = struct.unpack_from("<I2B", t, 2)
            return f"{self.declare(to, name)} : {length}"
        if kind == 0x1008:  # function
            to, _, _, arguments = struct.unpack_from("<I2HI", t, 2)
            return f"{self.declare(to, name)}({self.arguments(arguments)})"
        if kind == 0x1009:  # member function
            to, _, _, _, _, arguments = struct.unpack_from("<3I2HI", t, 2)
            return f"{self.declare(to, name)}({self.arguments(arguments)})"
        if kind in STRUCTS or kind in UNIONS or kind in ENUMS:
            return f"{self.head(t)[0]} {name}".strip()
        return f"type_{index:X} {name}".strip()

    def arguments(self, index):
        t = self.types[index - self.first]
        count, = struct.unpack_from("<I", t, 2)
        return ", ".join(self.declare(a) for a in struct.unpack_from(f"<{count}I", t, 6)) or "void"

    def size(self, index):
        if index < self.first:
            return 4 if index & 0x700 else {0x10: 1, 0x20: 1, 0x68: 1, 0x69: 1, 0x70: 1, 0x30: 1, 0x11: 2, 0x21: 2, 0x71: 2, 0x72: 2,
                                            0x73: 2, 0x13: 8, 0x23: 8, 0x76: 8, 0x77: 8, 0x41: 8}.get(index & 0xFF, 4)
        t = self.types[index - self.first]
        kind, = struct.unpack_from("<H", t)
        if kind == 0x1001:
            return self.size(struct.unpack_from("<I", t, 2)[0])
        if kind in (0x1003, 0x1503):
            return self.number(t, 10)[0]
        if kind in STRUCTS or kind in UNIONS:
            name, size, _ = self.head(t)
            if not size and name in self.named:  # a forward declaration
                return self.head(self.types[self.named[name][0] - self.first])[1]
            return size
        return 4

    def show(self, name):
        for index in self.named[name]:
            t = self.types[index - self.first]
            kind, = struct.unpack_from("<H", t)
            _, size, fields = self.head(t)
            word = STRUCTS.get(kind) or ("union" if kind in UNIONS else "enum")
            print(f"{word} {name}" + (f" // 0x{size:X} bytes" if size is not None else "") + "\n{")
            for field, type_, value in self.fields(fields):
                print(f"\t{field} = {value}," if type_ is None else f"\t{self.declare(type_, field)}; // 0x{value:X}")
            print("};\n")

    def functions(self):
        """[(object, name, type, locals, address)] of all objects. locals: [(on the stack, offset or register, name, type)]."""
        found = []
        data = self.stream(3)
        modules, = struct.unpack_from("<I", data, 24)
        at, end = 64, 64 + modules
        while at < end:
            stream, = struct.unpack_from("<H", data, at + 34)
            symbols, = struct.unpack_from("<I", data, at + 36)
            stop = data.index(b"\0", at + 64)
            name = data[at + 64:stop].decode("latin1")
            at = (data.index(b"\0", stop + 1) + 4) & ~3
            if stream == 0xFFFF:
                continue
            records, i, current = self.stream(stream)[:symbols], 4, None
            while i + 4 <= len(records):
                size, kind = struct.unpack_from("<2H", records, i)
                body, old = records[i + 4:i + 2 + size], kind < 0x1100
                if kind in PROCEDURES:
                    type_, offset, section = struct.unpack_from("<2IH", body, 24)
                    current = (name, self.string(body, 35, old)[0], type_, [], (section, offset))
                    found.append(current)
                elif kind in LOCALS and current:
                    if LOCALS[kind] == 8:
                        place, type_ = struct.unpack_from("<iI", body)
                    else:
                        type_, place = struct.unpack_from("<IH", body)
                    current[3].append((LOCALS[kind] == 8, place, self.string(body, LOCALS[kind], old)[0], type_))
                i += 2 + size
        return found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("pdb")
    parser.add_argument("what", choices=("type", "function", "file"))
    parser.add_argument("name", help="a name or a pattern with * and ?")
    args = parser.parse_args()
    pdb = Pdb(args.pdb)
    if args.what == "type":
        names = sorted(n for n in pdb.named if fnmatch.fnmatchcase(n, args.name))
        for name in names:
            pdb.show(name)
        return not names
    found = False
    for obj, name, type_, variables, address in sorted(pdb.functions(), key=lambda f: f[4]):
        if args.what == "file":
            if fnmatch.fnmatch(obj.replace("\\", "/").split("/")[-1].rsplit(".", 1)[0], args.name.rsplit(".", 1)[0]):
                found = True
                print(pdb.declare(type_, name) + ";")
        elif fnmatch.fnmatchcase(name, args.name):
            found = True
            print(f"{pdb.declare(type_, name)} // {obj}")
            for stack, place, local, kind in variables:
                print(f"\t{pdb.declare(kind, local)}; // " + (f"[ebp{place:+#x}]" if stack else "in a register"))
            print()
    return not found


if __name__ == "__main__":
    sys.exit(main())
