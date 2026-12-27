"""Check objdiff's matched functions against the XBE using the compiler's own relocations.

The split verifier checks the other side of the comparison. An erroneous
operand in the reconstructed map can survive splitting and disassembly.
Here the compiler supplies the symbol and addend for each operand.
"""

import collections
import struct
from pathlib import Path

import bootstrap
from name_statics import Compiled
from split import DIR32, EXCEPT_LIST, REL32, literal_size
from xbe import load as load_executable

TU_VERSION = "tu15_debug"


def original_xbe():
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")
    path = bootstrap.executable(config)
    if path.suffix.lower() != ".xbe":
        raise SystemExit(f"{bootstrap.VERSION}: strict TU1.5 verification requires an XBE; Windows PE is unsupported")
    if bootstrap.VERSION != TU_VERSION:
        raise SystemExit(f"{bootstrap.VERSION}: strict verification is only supported for {TU_VERSION}")
    if not path.is_file():
        raise SystemExit(f"Missing original XBE for {bootstrap.VERSION}: {path}")
    if bootstrap.sha256(path) != config["sha256"]["xbe"]:
        raise SystemExit(f"Wrong input XBE for {bootstrap.VERSION}: {path}")
    return load_executable(path)


def load_addresses():
    """Code, data and cleanup routines all use the same library names and folded aliases."""
    units = bootstrap.load_json(bootstrap.SPLIT_DIR / "units.json")
    names = bootstrap.load_json(bootstrap.SPLIT_DIR / "delink.json")["names"]
    folded = bootstrap.load_json(bootstrap.SPLIT_DIR / "folded.json")
    return units, Addresses(names, units, folded)


class Addresses:
    def __init__(self, names, units, aliases=None):
        self.public = collections.defaultdict(set)
        self.tables = collections.defaultdict(set)
        self.literals = {}
        self.aliases = aliases or {}
        folded = set(self.aliases.values())
        self.folded = collections.defaultdict(set)
        for entry in names:
            address, name = entry["addr"], entry["name"]
            if entry["public"] or (name == EXCEPT_LIST and address == 0):
                self.public[name].add(address)
            elif name.startswith(("__ehfuncinfo$", "__sehtable$")):
                # split.py names these tables after their functions, outside the unit's data.
                self.tables[name].add(address)
            for alias in entry.get("public_aliases", ()):
                self.public[alias].add(address)
            if name in folded:
                self.folded[name].add(address)
            if name.startswith("__real@"):
                self.literals[address] = len(name.removeprefix("__real@")) // 2
        for entries in units.values():
            for name, entry in entries.items():
                if entry["scope"] == "global":
                    self.public[name].add(entry["address"])

    def folded_locals(self, compiled, local):
        """folded.py renames references but leaves the defining COFF symbols in the object."""
        targets = {}
        if self.aliases:
            for symbol in compiled.coff.symbols:
                if not symbol or symbol.section <= 0 or symbol.name not in self.aliases:
                    continue
                name = self.aliases[symbol.name]
                values = self.folded.get(name)
                if not values or len(values) != 1 or name in self.public:
                    continue
                address, = values
                if symbol.name in local and self.resolve(symbol.name, local, symbol) == address:
                    targets[name] = address
                elif name in self.tables and symbol.name.startswith(("__ehfuncinfo$", "__sehtable$")):
                    targets[name] = address
        return targets

    def resolve(self, name, local, symbol, folded=None):
        """A private target needs a definition in this object, including before folding."""
        if symbol.section == -1:  # IMAGE_SYM_ABSOLUTE
            return symbol.value
        if symbol.section < 0 or (symbol.section == 0 and symbol.storage != 2):
            return None
        if symbol.section == 0 and folded and name in folded:
            return folded[name]
        if symbol.section > 0 and name in local:
            scope = local[name].get("scope")
            if scope and symbol.storage != (2 if scope == "global" else 3):
                return None
            return local[name]["address"]
        if symbol.section > 0 and symbol.storage == 3:
            values = self.tables.get(name)
        else:
            values = self.public.get(name)
        if values and len(values) == 1:
            return next(iter(values))
        return None


def pooled_value(xbe, compiled, symbol, address, literals):
    """The linker can fold a file-local real into a pool or share a string suffix."""
    if symbol.section <= 0:
        return False
    section = compiled.coff.sections[symbol.section - 1]
    if section.name != ".rdata":
        return False
    value = section.data[symbol.value:compiled.end(symbol)]
    if symbol.name.startswith("??_C@"):
        # The compiler emits one literal per COMDAT. A NUL inside it need not be the end.
        width = 2 if symbol.name.startswith("??_C@_1") else 1
        size = literal_size(symbol.name)
        if (size and size != len(value)) or len(value) % width or not value.endswith(bytes(width)):
            return False
    elif symbol.name.startswith("__real@"):
        if value[::-1].hex() != symbol.name.removeprefix("__real@").lower():
            return False
    elif symbol.storage != 3 or len(value) not in (4, 8) or literals.get(address) != len(value):
        return False
    if any(symbol.value <= at < symbol.value + len(value) for at, _, _ in section.relocations):
        return False
    original = xbe.section_at(address)
    return bool(value and original and original.name == ".rdata" and address + len(value) <= original.raw_end
                and xbe.read(address, len(value)) == value)


def check_function(xbe, compiled, function, entry, local, addresses, mappings, folded=None):
    start, size = entry["address"], entry["size"]
    text = xbe.section(".text")
    if size <= 0 or not text.va <= start < start + size <= text.raw_end:
        raise ValueError(f"invalid function range at {start:#x}")
    if not 0 < function.section <= len(compiled.coff.sections):
        raise ValueError(f"invalid section for {function.name}")
    section = compiled.coff.sections[function.section - 1]
    if section.name != ".text":
        raise ValueError(f"expected code in .text, found {section.name}")
    # A cleanup range starts at a private label and has no function linkage.
    if "scope" in entry and function.storage != (2 if entry["scope"] == "global" else 3):
        raise ValueError(f"expected {entry['scope']} linkage for {function.name}")
    raw = section.data[function.value:compiled.end(function)]
    if len(raw) < size or raw[size:].strip(b"\xcc"):
        raise ValueError(f"expected {size} bytes, compiled {len(raw)} including padding")
    code = bytearray(raw[:size])
    original = xbe.read(start, size)
    count = end = 0
    for at, index, kind in sorted(section.relocations):
        offset = at - function.value
        if offset + 4 <= 0 or offset >= len(raw):
            continue
        if kind not in (DIR32, REL32) or offset < end or offset + 4 > size:
            raise ValueError(f"invalid relocation at +{offset:#x}")
        if not 0 <= index < len(compiled.coff.symbols) or compiled.coff.symbols[index] is None:
            raise ValueError(f"invalid symbol index {index} at +{offset:#x}")
        end = offset + 4
        addend, = struct.unpack_from("<i", raw, offset)
        symbol, addend = compiled.owner(compiled.coff.symbols[index], addend)
        base = start + offset + 4 if kind == REL32 else 0
        wanted, = struct.unpack_from("<I", original, offset)
        expected = (wanted + base - addend) & 0xFFFFFFFF
        name = mappings.get(symbol.name, symbol.name)
        if symbol == function:
            address = start
        elif symbol.section == function.section and name.startswith(("$", ".")):
            # The linker can place the next function in this section elsewhere in the XBE.
            if not function.value <= symbol.value < function.value + size:
                raise ValueError(f"+{offset:#x}: {name} lies outside {function.name}")
            address = start + symbol.value - function.value
        else:
            address = addresses.resolve(name, local, symbol, folded)
        literal = symbol.section > 0 and name.startswith(("??_C@", "__real@"))
        if address != expected or literal:
            # An equal bit pattern elsewhere cannot override an identified variable.
            unnamed = address is None and name not in local and symbol.storage == 3
            if not (literal or unnamed) or kind != DIR32 or not pooled_value(
                    xbe, compiled, symbol, expected, addresses.literals):
                raise ValueError(f"+{offset:#x}: cannot resolve {name} to {expected:#x}")
            address = expected
        struct.pack_into("<I", code, offset, (address + addend - base) & 0xFFFFFFFF)
        count += 1
    if code != original:
        offset = next(i for i in range(size) if code[i] != original[i])
        raise ValueError(f"instruction bytes differ at +{offset:#x}")
    return count


def unique_definitions(symbols):
    """A bare name cannot identify one of two local definitions in the same object."""
    definitions = {}
    for symbol in symbols:
        if symbol.name in definitions:
            raise ValueError(f"ambiguous definition for {symbol.name}")
        definitions[symbol.name] = symbol
    return definitions


def reported_matches(target, entries, unit):
    """An omitted function must not make an incomplete object look complete."""
    expected = {name: e["size"] for name, e in entries.items() if "section" not in e}
    rows = unit.get("functions", [])
    sizes = {f["name"]: int(f["size"]) for f in rows}
    if len(rows) != len(sizes) or sizes != expected:
        raise SystemExit(f"{target}: function inventory differs from the split")
    matches = [f["name"] for f in rows if f.get("fuzzy_match_percent") == 100]
    measures = unit["measures"]
    for kind, names in (("total", sizes), ("matched", matches)):
        if int(measures.get(f"{kind}_functions", 0)) != len(names) or \
                int(measures.get(f"{kind}_code", 0)) != sum(sizes[name] for name in names):
            raise SystemExit(f"{target}: function inventory disagrees with {kind} counts")
    return matches


def verify(project, report, folder):
    xbe = original_xbe()
    units, addresses = load_addresses()
    reports = {unit["name"]: unit for unit in report["units"]}
    checked = total = relocations = 0
    errors = []
    for unit in project["units"]:
        target = (Path(folder) / unit["target_path"]).resolve().relative_to(bootstrap.TARGET_DIR.resolve())
        entries = units[target.as_posix()]
        matches = reported_matches(target, entries, reports[unit["name"]])
        if not matches:
            continue
        if "base_path" not in unit:
            raise SystemExit(f"{unit['name']}: matches reported without a compiled object")
        compiled = Compiled(Path(folder) / unit["base_path"])
        folded = addresses.folded_locals(compiled, entries)
        functions = unique_definitions(compiled.functions())
        mapping = unit.get("symbol_mappings", {})
        original_names = {base: target for target, base in mapping.items()}
        seen = set()
        for name in matches:
            entry = entries[name]
            symbol = functions.get(mapping.get(name, name))
            if not symbol:
                raise SystemExit(f"{target}: missing compiled definition for {name}")
            if symbol.name in seen:
                raise SystemExit(f"{target}: duplicate match for {name}")
            seen.add(symbol.name)
            try:
                relocations += check_function(xbe, compiled, symbol, entry, entries, addresses, original_names, folded)
            except ValueError as error:
                errors.append(f"{target}: {name} at {entry['address']:#x}: {error}")
                continue
            total += entry["size"]
            checked += 1
    if errors:
        examples = "\n".join(errors[:10])
        raise SystemExit(f"{examples}\n{len(errors)} of {checked + len(errors)} reported matches failed verification.")
    measures = report["measures"]
    if checked != int(measures.get("matched_functions", 0)) or total != int(measures.get("matched_code", 0)):
        raise SystemExit("The verified functions and bytes do not account for the reported matches")
    print(f"Verified against {xbe.name}: {checked} functions, {total} bytes, {relocations} compiler relocations.")
