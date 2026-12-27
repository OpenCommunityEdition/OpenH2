"""Microsoft linker .map reader."""

import collections
import re
from dataclasses import dataclass, replace
from pathlib import Path

SEGMENT = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8}) ([0-9a-f]{8})H (\S+)\s+(CODE|DATA)$")
SYMBOL = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8})       (\S+)\s+([0-9a-f]{8}) (f)?\s*(?:(i)\s+)?(\S.*)?$")

REBUILT = "# Rebuilt by tools/rebuild_map.py"


@dataclass(frozen=True)
class Contribution:
    segment: int
    offset: int
    size: int
    name: str


@dataclass(frozen=True)
class Symbol:
    segment: int
    offset: int
    name: str
    address: int  # as the map gives it (Rva+Base)
    function: bool
    inline: bool
    static: bool
    library: str
    object: str

    @property
    def label(self):
        """Compiler-generated label (jump target, unwind funclet), not a function."""
        return self.name.startswith("$L")


class LinkerMap:
    def __init__(self, path):
        text = Path(path).read_text(encoding="latin1").replace("\r", "")
        if text.startswith(REBUILT):
            return self.read_rebuilt(text)
        self.timestamp = int(re.search(r"Timestamp is ([0-9a-f]+)", text)[1], 16)
        self.base = int(re.search(r"Preferred load address is ([0-9a-f]+)", text)[1], 16)
        self.contributions = []
        self.symbols = []
        sizes = {}
        static = False
        for line in text.split("\n"):
            if line.startswith(" Static symbols"):
                static = True
            elif m := SEGMENT.match(line):
                c = Contribution(int(m[1], 16), int(m[2], 16), int(m[3], 16), m[4])
                self.contributions.append(c)
                sizes[c.segment] = max(sizes.get(c.segment, 0), c.offset + c.size)
            elif m := SYMBOL.match(line):
                segment, offset = int(m[1], 16), int(m[2], 16)
                # Symbols of discarded COMDATs keep an offset outside of their segment.
                if offset > sizes.get(segment, -1):
                    continue
                library, _, obj = (m[7] or "").rpartition(":")
                self.symbols.append(Symbol(segment, offset, m[3], int(m[4], 16), bool(m[5]), bool(m[6]),
                                           static, library, obj))

    def read_rebuilt(self, text):
        """The map.txt of a program without a map: ADDRESS KIND EVIDENCE LIBRARY:OBJECT NAME, see tools/rebuild_map.py."""
        self.contributions, self.symbols = [], []
        for line in text.split("\n"):
            fields = line.split("#", 1)[0].split()
            if len(fields) == 2:
                setattr(self, fields[0], int(fields[1], 16))
            elif fields:
                address, kind, _, home, name = fields
                library, _, obj = home.rpartition(":")
                address = int(address, 16)
                self.symbols.append(Symbol(1, address - self.base, name, address, kind[0] == "f", False, kind.endswith("s"),
                                           "" if library == "executable" else library, "" if obj == "-" else obj))

    def correct_homes(self, other, more=()):
        """Functions the linker folded into one from another object are listed under the object of that one when they are
        static. Take their object from the map of another version of the same code, where nothing was folded, and from `more`, (name, object)
        of static functions that map lacks."""
        name = lambda s: s.name.split("@@")[0]
        homes = collections.defaultdict(set)
        for s in other.symbols:
            if s.function and s.static:
                homes[name(s)].add(s.object)
        for symbol, home in more:
            homes[symbol.split("@@")[0]].add(home)
        exact = collections.defaultdict(set)
        for symbol, home in more:
            exact[symbol].add(home)
        libraries = {s.object: s.library for s in self.symbols if s.object}
        shared = collections.Counter(s.address for s in self.symbols if s.function)
        # Equal statics of several objects became one: the map lists it once for each, but always with the same object.
        copies = collections.defaultdict(list)
        for i, s in enumerate(self.symbols):
            if s.function and s.static:
                copies[s.address, s.name].append(i)
        for (_, _), places in copies.items():
            objects = sorted(homes[name(self.symbols[places[0]])] & libraries.keys())
            if len(places) > 1 and len(places) == len(objects):
                for i, home in zip(places, objects):
                    self.symbols[i] = replace(self.symbols[i], object=home, library=libraries[home])
        for i, s in enumerate(self.symbols):
            # Overloads share the short name: a line with the whole name decides first.
            found = exact[s.name] if len(exact[s.name]) == 1 else homes[name(s)]
            if s.function and s.static and shared[s.address] > 1 and len(found) == 1:
                home, = found
                if home != s.object and home in libraries:
                    self.symbols[i] = replace(s, object=home, library=libraries[home])
