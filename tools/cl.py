#!/usr/bin/env python3
"""Run cl.exe and turn its /showIncludes output into a depfile for ninja.

usage: cl.py DEPFILE OBJECT SOURCE COMMAND...

cl.exe runs in versions/<build>/build/cl. The original was compiled two folders below its root as well: __FILE__ in the
headers reads ..\\..\\source\\... and ..\\..\\external_libraries\\..., and those strings have to match. For the second, bootstrap.py makes a
link to external_libraries in the folder of each version.
"""

import functools
import os
import re
import struct
import subprocess
import sys

import folded
from cl_cache import Cache

NOTE = "Note: including file:"
LABEL = re.compile(rb"\$[A-Za-z_]\w*\$\d+")


@functools.lru_cache(maxsize=None)
def listing(directory):
    return {name.lower(): name for name in os.listdir(directory)}


def on_disk(path):
    """The path with the case its files really have. Sources write xtl.h for XTL.h, and ninja would keep
    rebuilding for a header it cannot find."""
    if os.path.exists(path):
        return path
    found = ""
    for part in path.split("/"):
        candidate = os.path.join(found, part)
        if part != ".." and not os.path.exists(candidate):
            candidate = os.path.join(found, listing(found or ".").get(part.lower(), part))
        found = candidate
    return found


def link_names(path):
    """Make exception handlers and virtual tables comparable with the original's.

    A function with a C++ exception handler has `__ehhandler$name` in a section .text$x, which loads the address of
    a table the compiler calls $T958 or so. The linker merged that section into .text, and tools/split.py calls the
    table __ehfuncinfo$name. Do the same here.

    Virtual tables refer to the deleting destructor as ??_E, a weak external that stands for ??_G when nothing
    deletes arrays of the class. Refer to ??_G, as the linker did.

    With /Z7, the labels of goto and __asm are symbols, $cleanup$25724. objdiff would end the function there, so move
    them out of its section."""
    with open(path, "rb") as f:
        data = bytearray(f.read())
    sections, _, symbols, count, optional = struct.unpack_from("<H3IH", data, 2)
    strings = symbols + count * 18
    header = lambda section: 20 + optional + (section - 1) * 40

    def name(index):
        at = symbols + index * 18
        if data[at:at + 4] != b"\0\0\0\0":
            return bytes(data[at:at + 8]).rstrip(b"\0")
        start = strings + struct.unpack_from("<I", data, at + 4)[0]
        return bytes(data[start:data.index(b"\0", start)])

    renamed, aliases, functions = {}, {}, []
    index = 0
    while index < count:
        at = symbols + index * 18
        value, section, _, _, aux = struct.unpack_from("<IhH2B", data, at + 8)
        if section > 0 and name(index).startswith(b"__ehhandler$"):
            relocations, _, relocation_count = struct.unpack_from("<2IH", data, header(section) + 24)
            for i in range(relocation_count):
                offset, target, _ = struct.unpack_from("<2IH", data, relocations + i * 10)
                if offset == value + 1 and name(target).startswith(b"$T"):  # mov eax, table
                    renamed[target] = b"__ehfuncinfo$" + name(index)[len(b"__ehhandler$"):]
        if data[at + 17] and data[at + 16] == 105 and name(index).startswith(b"??_E"):  # weak external
            aliases[index], = struct.unpack_from("<I", data, at + 18)
        kind, = struct.unpack_from("<H", data, at + 14)
        if section > 0 and LABEL.fullmatch(name(index)) and not kind:
            struct.pack_into("<h", data, at + 12, -2)  # IMAGE_SYM_DEBUG
        if section > 0 and kind == 0x20:
            functions.append((value, section, kind, name(index)))
        index += 1 + aux
    for section in range(1, sections + 1):
        relocations, _, relocation_count = struct.unpack_from("<2IH", data, header(section) + 24)
        # A function with __try starts with `push -1; push table; push ___except_handler3`.
        for i in range(relocation_count - 1):
            offset, target, _, after, handler = struct.unpack_from("<2IH2I", data, relocations + i * 10)
            if after == offset + 5 and name(target).startswith(b"$T") and name(handler) == b"__except_handler3":
                function = max((v, n) for v, s, t, n in functions if s == section and v <= offset)[1]
                renamed[target] = b"__sehtable$" + function
        for i in range(relocation_count):
            target, = struct.unpack_from("<I", data, relocations + i * 10 + 4)
            struct.pack_into("<I", data, relocations + i * 10 + 4, aliases.get(target, target))
        if data[header(section):header(section) + 6] == b".text$":  # $x: handlers, $yd: destructors of statics
            data[header(section):header(section) + 8] = b".text\0\0\0"
    for index, new in renamed.items():
        struct.pack_into("<2I", data, symbols + index * 18, 0, len(data) - strings)
        data += new + b"\0"
    struct.pack_into("<I", data, strings, len(data) - strings)
    with open(path, "wb") as f:
        f.write(data)


def folded_names(path):
    """The list split.py wrote for the version this object belongs to: build/<version>/obj/... or $HALO2_FOLDED."""
    return os.environ.get("HALO2_FOLDED") or os.path.join(*path.replace("\\", "/").split("/")[:2], "split", "folded.json")


def write_depfile(depfile, obj, source, headers):
    escape = lambda p: p.replace("\\", "/").replace(" ", "\\ ")
    with open(depfile, "w", encoding="utf-8") as f:
        f.write(f"{escape(obj)}: " + " \\\n  ".join(escape(h) for h in [source] + headers) + "\n")


def main():
    depfile, obj, source, *command = sys.argv[1:]
    own = re.match(r"versions/[^/]+/(?=source/)", source)
    CWD = os.path.join(os.environ.get("HALO2_FOLDER", own[0] if own else ""), "build", "cl")
    os.makedirs(CWD, exist_ok=True)
    cache = Cache(source, command)
    kept = cache.load(obj, folded_names(obj))
    if kept:
        headers, messages = kept
        for message in messages:
            print(message)
        write_depfile(depfile, obj, source, headers)
        return 0
    inside = lambda path: os.path.relpath(path, CWD).replace("/", "\\")
    result = subprocess.run(command + ["/showIncludes", "/c", inside(source), f"/Fo{inside(obj)}"], cwd=CWD,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    headers, messages = [], []
    for line in result.stdout.decode("latin1").splitlines():
        if line.startswith(NOTE):
            path = line[len(NOTE):].strip().replace("\\", "/")
            if os.name != "nt" and path[1:3] == ":/":
                path = path[2:]  # wibo and Wine show Unix paths on drive Z:
            path = os.path.relpath(os.path.join(CWD, path)).replace(os.sep, "/")
            path = on_disk(re.sub(r"^versions/[^/]+/(?=external_libraries/)", "", path))
            if path not in headers:
                headers.append(path)
        elif line.strip() != os.path.basename(source):
            print(line)
            messages.append(line)
    if result.returncode == 0:
        link_names(obj)
        folded.rewrite(obj, folded.load(folded_names(obj)))
        write_depfile(depfile, obj, source, headers)
        cache.save(obj, headers, messages, folded_names(obj))
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
