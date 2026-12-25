"""Minimal reader for i386 COFF objects."""

import struct
from collections import namedtuple
from pathlib import Path

Section = namedtuple("Section", "name data relocations size flags")
Symbol = namedtuple("Symbol", "name value section type storage")


class Coff:
    def __init__(self, path):
        d = Path(path).read_bytes()
        machine, count, _, symbols, symbol_count, optional, _ = struct.unpack_from("<2H3I2H", d)
        if machine != 0x14C:
            raise ValueError(f"{path} is not an i386 COFF object")
        strings = symbols + symbol_count * 18

        def text(offset):
            return d[strings + offset:d.index(b"\0", strings + offset)].decode("latin1")

        self.symbols = [None] * symbol_count
        i = 0
        while i < symbol_count:
            raw, value, section, kind, storage, aux = struct.unpack_from("<8sIhH2B", d, symbols + i * 18)
            name = text(struct.unpack_from("<I", raw, 4)[0]) if raw[:4] == b"\0\0\0\0" else \
                raw.rstrip(b"\0").decode("latin1")
            self.symbols[i] = Symbol(name, value, section, kind, storage)
            i += 1 + aux
        self.sections = []
        for i in range(count):
            raw, _, _, size, offset, relocs, _, reloc_count, _, flags = \
                struct.unpack_from("<8s6I2HI", d, 20 + optional + i * 40)
            name = raw.rstrip(b"\0").decode("latin1")
            if name.startswith("/"):
                name = text(int(name[1:]))
            first = 0
            if flags & 0x01000000:  # more than 65535 relocations: the first holds the count
                reloc_count, first = struct.unpack_from("<I", d, relocs)[0], 1
            self.sections.append(Section(
                name, d[offset:offset + size] if offset else b"",
                [struct.unpack_from("<IIH", d, relocs + r * 10) for r in range(first, reloc_count)], size, flags))
