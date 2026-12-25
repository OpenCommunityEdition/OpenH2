"""Functions the linker folded.

An optimized build is linked with /OPT:ICF: functions with the same code share one address, and the map lists all of
their names for it. Which of them a call means cannot be told from the executable. So both sides, the split objects and
ours, refer to a folded function by the same one of its names: split.py writes them to folded.json as {name: chosen name}.
"""

import functools
import json
import struct
from pathlib import Path


@functools.lru_cache(maxsize=None)
def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8")) if Path(path).exists() else {}


def rename_references(data, aliases):
    """Aim the relocations of a COFF object at the chosen names. Returns the new contents of the file."""
    data = bytearray(data)
    sections, _, table, count, optional = struct.unpack_from("<H3IH", data, 2)
    strings = bytearray(data[table + count * 18:])
    symbols = bytearray(data[table:table + count * 18])
    names, defined, i = {}, {}, 0
    while i < count:
        raw = symbols[i * 18:i * 18 + 8]
        if raw[:4] == b"\0\0\0\0":
            start, = struct.unpack_from("<I", raw, 4)
            names[i] = strings[start:strings.index(b"\0", start)].decode("latin1")
        else:
            names[i] = raw.rstrip(b"\0").decode("latin1")
        section, = struct.unpack_from("<h", symbols, i * 18 + 12)
        if section > 0 or names[i] not in defined:
            defined[names[i]] = i
        i += 1 + symbols[i * 18 + 17]
    changed = False
    for section in range(sections):
        header = 20 + optional + section * 40
        relocations, _, number, _, flags = struct.unpack_from("<2I2HI", data, header + 24)
        first = 0
        if flags & 0x01000000:  # more than 65535 relocations: the first holds the count
            number, first = struct.unpack_from("<I", data, relocations)[0], 1
        if data[header:header + 6] == b".debug":
            continue
        for r in range(first, number):
            at = relocations + r * 10 + 4
            chosen = aliases.get(names.get(struct.unpack_from("<I", data, at)[0]))
            if chosen is None:
                continue
            if chosen not in defined:
                defined[chosen] = len(symbols) // 18
                symbols += struct.pack("<IIIhHBB", 0, len(strings), 0, 0, 0x20, 2, 0)
                strings += chosen.encode("latin1") + b"\0"
            struct.pack_into("<I", data, at, defined[chosen])
            changed = True
    if not changed:
        return bytes(data)
    struct.pack_into("<I", strings, 0, len(strings))
    struct.pack_into("<I", data, 12, len(symbols) // 18)
    return bytes(data[:table] + symbols + strings)


def rewrite(path, aliases):
    old = Path(path).read_bytes()
    new = rename_references(old, aliases) if aliases else old
    if new != old:
        Path(path).write_bytes(new)
