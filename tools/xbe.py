"""Reader for original Xbox executables (.xbe), and an XBE -> PE wrapper for tools that only read PE. Windows programs (.exe) are
read through the same interface: `load` takes either."""

import struct
from dataclasses import dataclass
from pathlib import Path

# XBE section flags
WRITABLE = 0x1
EXECUTABLE = 0x4


@dataclass(frozen=True)
class Section:
    name: str
    flags: int
    va: int
    vsize: int
    raw_offset: int
    raw_size: int

    @property
    def end(self):
        return self.va + max(self.vsize, self.raw_size)

    @property
    def raw_end(self):
        return self.va + self.raw_size

    @property
    def writable(self):
        return bool(self.flags & WRITABLE)

    @property
    def executable(self):
        return bool(self.flags & EXECUTABLE)


@dataclass(frozen=True)
class Library:
    name: str
    major: int
    minor: int
    build: int
    qfe: int
    debug: bool


class Xbe:
    def __init__(self, path):
        self.name = Path(path).name
        self.data = data = Path(path).read_bytes()
        if data[:4] != b"XBEH":
            raise ValueError(f"{path} is not an XBE")
        self.base = self._u32(0x104)
        self.timestamp = self._u32(0x114)
        self.pe_base = self._u32(0x13C)
        self.pe_timestamp = self._u32(0x148)
        count, headers = self._u32(0x11C), self._u32(0x120) - self.base
        self.sections = []
        for i in range(count):
            flags, va, vsize, raw, raw_size, name = struct.unpack_from("<6I", data, headers + i * 56)
            self.sections.append(Section(self._cstr(name - self.base), flags, va, vsize, raw, raw_size))
        count, libraries = self._u32(0x160), self._u32(0x164) - self.base
        self.libraries = []
        for i in range(count):
            name, major, minor, build, flags = struct.unpack_from("<8s4H", data, libraries + i * 16)
            self.libraries.append(Library(name.rstrip(b"\0").decode("latin1"), major, minor, build,
                                          flags & 0x1FFF, bool(flags & 0x8000)))

    def _u32(self, offset):
        return struct.unpack_from("<I", self.data, offset)[0]

    def _cstr(self, offset):
        return self.data[offset:self.data.index(b"\0", offset)].decode("latin1")

    def section(self, name):
        return next(s for s in self.sections if s.name == name)

    def section_at(self, va):
        return next((s for s in self.sections if s.va <= va < s.end), None)

    def read(self, va, size):
        """`size` bytes at `va`; the part of a section past its raw data reads as zero."""
        section = self.section_at(va)
        if section is None:
            raise ValueError(f"{va:#x} is not in any section")
        start = section.raw_offset + va - section.va
        stop = min(start + size, section.raw_offset + section.raw_size)
        return self.data[start:max(start, stop)].ljust(size, b"\0")

    def to_pe(self):
        """The same sections at the same addresses, in a minimal PE32 container."""
        align = 0x200
        headers_size = (0x40 + 4 + 20 + 0xE0 + 40 * len(self.sections) + align - 1) & ~(align - 1)
        body = bytearray()
        table = bytearray()
        for s in self.sections:
            raw = self.data[s.raw_offset:s.raw_offset + s.raw_size]
            characteristics = 0x40000000 | (0x80000000 if s.writable else 0)
            characteristics |= 0x20000020 if s.executable else 0x40
            table += struct.pack("<8s6I2HI", s.name.encode("latin1")[:8], max(s.vsize, s.raw_size),
                                 s.va - self.base, len(raw), headers_size + len(body), 0, 0, 0, 0,
                                 characteristics)
            body += raw.ljust((len(raw) + align - 1) & ~(align - 1), b"\0")
        dos = b"MZ".ljust(0x3C, b"\0") + struct.pack("<I", 0x40)
        coff = b"PE\0\0" + struct.pack("<2H3I2H", 0x14C, len(self.sections), self.pe_timestamp, 0, 0, 0xE0, 0x103)
        image_size = (max(s.end for s in self.sections) - self.base + 0xFFF) & ~0xFFF
        optional = struct.pack("<H2B9I6H4I2H6I", 0x10B, 7, 10, 0, 0, 0, 0, 0, 0, self.base, 0x20, align,
                               4, 0, 0, 0, 4, 0, 0, image_size, headers_size, 0, 14, 0,
                               0x100000, 0x1000, 0x100000, 0x1000, 0, 16).ljust(0xE0, b"\0")
        return (dos + coff + optional + bytes(table)).ljust(headers_size, b"\0") + bytes(body)


class Pe(Xbe):
    """A Windows program."""

    def __init__(self, path):
        self.name = Path(path).name
        self.data = data = Path(path).read_bytes()
        header = self._u32(0x3C)
        if data[:2] != b"MZ" or data[header:header + 4] != b"PE\0\0":
            raise ValueError(f"{path} is no Windows program")
        count, self.pe_timestamp, optional = *struct.unpack_from("<HI", data, header + 6), struct.unpack_from("<H", data, header + 20)[0]
        self.timestamp = self.pe_timestamp
        self.base = self.pe_base = self._u32(header + 52)
        self.sections, self.libraries = [], []
        for i in range(count):
            name, vsize, va, raw_size, raw, flags = struct.unpack_from("<8s4I12xI", data, header + 24 + optional + i * 40)
            kind = (WRITABLE if flags & 0x80000000 else 0) | (EXECUTABLE if flags & 0x20000000 else 0)
            self.sections.append(Section(name.rstrip(b"\0").decode("latin1"), kind, self.base + va, vsize, raw, raw_size))


def load(path):
    """The executable of a version, of either kind."""
    return (Pe if Path(path).suffix.lower() == ".exe" else Xbe)(path)
