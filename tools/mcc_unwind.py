"""Verify source destructor identifications via the x64 C++ unwind map.

Use --objects DIR for previously compiled MCC objects (DIR/unit/name.obj).
With no object directory, rebuild only the translation units cited by the notes.
No cleanup funclet is added to the inventory or counted as matched code.
"""

import argparse
import hashlib
import re
import struct
import tempfile
from pathlib import Path

import mcc
from mcc_find import Search


NOTE = re.compile(r"([0-9a-f]+) (\S+) by owner ([0-9a-f]+) unwind ([0-9a-f]+) state (\d+) cleanup ([0-9a-f]+)")


def notes(path):
    seen = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        if " by owner " not in line or " unwind " not in line:
            continue
        match = NOTE.fullmatch(line.removeprefix("# ").strip())
        if not match:
            raise ValueError(f"Invalid unwind note {line}")
        target, label, owner, unwind, state, cleanup = match.groups()
        target = int(target, 16)
        if target in seen:
            raise ValueError(f"Duplicate unwind proof for {target:x}")
        seen.add(target)
        yield target, label, int(owner, 16), int(unwind, 16), int(state), int(cleanup, 16)
    if not seen:
        raise ValueError("No unwind evidence found")


def unwind_info(image):
    rva, size = struct.unpack_from("<II", image.data, image.directories + 24)
    start = image.offset(rva)
    records = struct.iter_unpack("<III", image.data[start:start + size])
    return {image.base + va: image.base + info for va, _, info in records}


def actions(image, info):
    """Read the state-to-cleanup table used by the VC 14.16 C++ handler."""
    start = image.offset(info - image.base)
    flags, _, count, _ = struct.unpack_from("<4B", image.data, start)
    if flags & 7 != 1 or not flags & 0x18 or flags & 0x20:
        raise ValueError(f"Expected C++ handler at {info:x}")
    # Each unwind code occupies two bytes. The handler RVA is four-byte aligned.
    func_info, = struct.unpack_from("<I", image.data, start + 8 + ((count + 1) // 2) * 4)
    magic, size, rva = struct.unpack_from("<III", image.data, image.offset(func_info))
    if magic != 0x19930522 or not 0 < size <= 4096:
        raise ValueError(f"Unsupported C++ FuncInfo at {func_info:x}")
    pos = image.offset(rva)
    states = struct.iter_unpack("<iI", image.data[pos:pos + size * 8])
    return [(previous, image.base + addr if addr else None) for previous, addr in states]


def state_map(path, owner):
    """Read the actual .xdata relocation order. MSVC can permute ?dtor$ numbers."""
    data = path.read_bytes()
    machine, _, _, table, count, optional, _ = struct.unpack_from("<2H3I2H", data)
    if machine != 0x8664 or optional:
        raise ValueError(f"Not an AMD64 object {path}")
    strings = table + count * 18
    symbols = {}
    section = None
    i = 0
    while i < count:
        raw, offset, home, _, _, aux = struct.unpack_from("<8sIhH2B", data, table + 18 * i)
        if raw[:4] == bytes(4):
            at = strings + int.from_bytes(raw[4:], "little")
            raw = data[at:data.index(0, at)]
        name = raw.rstrip(bytes(1)).decode("latin1")
        symbols[i] = name
        if name == "$stateUnwindMap$" + owner and home > 0:
            if offset or section:
                raise ValueError(f"Ambiguous state map for {owner}")
            section = home
        i += 1 + aux
    if not section:
        raise ValueError(f"Missing state map for {owner}")
    pos = 20 + (section - 1) * 40
    if data[pos:pos + 6] != b".xdata":
        raise ValueError(f"Unexpected state map section for {owner}")
    size, at, rel, _, count = struct.unpack_from("<4IH", data, pos + 16)
    states = list(struct.iter_unpack("<iI", data[at:at + size]))
    for i in range(count):
        offset, symbol, kind = struct.unpack_from("<IIH", data, rel + i * 10)
        index = offset // 8
        previous, addend = states[index]
        if offset % 8 != 4 or kind != 3 or addend:
            raise ValueError(f"Unexpected state relocation for {owner}")
        states[index] = previous, symbols[symbol]
    return states


def verify_state(original, compiled, index, cleanup):
    if [(s, bool(a)) for s, a in original] != [(s, bool(a)) for s, a in compiled]:
        raise ValueError("Unwind state transitions differ")
    if not 0 <= index < len(original) or original[index][1] != cleanup:
        raise ValueError(f"Unverified state {index} for cleanup {cleanup:x}")
    funclet = compiled[index][1]
    if not funclet.startswith("?dtor$"):
        raise ValueError(f"Unexpected cleanup symbol {funclet}")
    return funclet


def destructor_label(name):
    if name.startswith("??1?$c_slot2@V"):
        return "~c_slot2<" + name.split("@V", 1)[1].split("@", 1)[0] + ">"
    if not name.startswith("??1"):
        raise ValueError(f"Not an ordinary destructor {name}")
    return "~" + name[3:].split("@", 1)[0]


def cleanup_addresses(original, compiled):
    """Bind all cleanup funclets to their original slots, including non-tail calls."""
    addresses = {}
    for (_, va), (_, name) in zip(original, compiled, strict=True):
        if not name and not va:
            continue
        if not va or not name or not name.startswith("?dtor$"):
            raise ValueError(f"Unexpected cleanup entry {name}")
        if addresses.setdefault(name, va) != va:
            raise ValueError(f"Inconsistent cleanup address for {name}")
    return addresses


def verify(image, address, bound, path, owner, name, state, cleanup, expected):
    original = actions(image, bound)
    compiled = state_map(path, owner)
    funclet = verify_state(original, compiled, state, cleanup)
    cleanups = cleanup_addresses(original, compiled)
    for symbol, va in cleanups.items():
        if symbol in address and address[symbol] != va:
            raise ValueError(f"Conflicting cleanup location for {symbol}")
    references = list(mcc.object_functions(path, {funclet}))
    if len(references) != 1:
        raise ValueError(f"Missing cleanup function {funclet}")
    _, code, refs = references[0]
    # The proof requires a direct, unadjusted call or jump to this exact symbol.
    if len(refs) != 1 or refs[0][1:] != (4, name, None):
        raise ValueError(f"Ambiguous cleanup references for {name}")
    pos = refs[0][0]
    if not pos or code[pos-1] not in (0xe8, 0xe9) or code[pos:pos+4] != bytes(4):
        raise ValueError(f"No direct transfer to {name}")
    wanted = {name, owner, *cleanups}
    linked = dict(mcc.linked_functions(path, {**address, **cleanups}, wanted, image.base, image=image))
    if linked.keys() != wanted:
        raise ValueError(f"Missing object symbols {wanted - linked.keys()}")
    for sym, body in linked.items():
        va = cleanups[sym] if sym in cleanups else address[sym]
        if sym not in cleanups and len(body) != expected[sym]:
            raise ValueError(f"Incorrect length for {sym}")
        if not image.data.startswith(body, image.offset(va - image.base)):
            raise ValueError(f"Bytes differ for {sym} at {va:x}")


def adjacent_vcall(ranges, path, address, owner, target, size):
    """A compiler vcall thunk can start on a four-byte boundary after a destructor."""
    end = target + size
    start = (end + 3) & ~3
    if start == end or start % 16 == 0 or not owner.startswith("??0"):
        return False
    image = ranges.image
    pad = image.offset(end - image.base)
    if pad is None or not image.data.startswith(b"\xcc" * (start - end), pad):
        return False
    # Only accept the constructor's own vcall target, independently referenced
    # by a RIP-relative LEA. Verify the emitted thunk without counting its code.
    prefix = "??_9" + owner[3:].split("@@", 1)[0] + "@@"
    for _, code, refs in mcc.object_functions(path, {owner}):
        for offset, kind, symbol, local in refs:
            if kind != 4 or local is not None or address.get(symbol) != start or not symbol.startswith(prefix):
                continue
            if offset < 3 or code[offset - 2] != 0x8d or code[offset - 1] & 0xc7 != 5:
                continue
            if code[offset:offset + 4] != bytes(4):
                continue
            for _, thunk, relocations in mcc.object_functions(path, {symbol}):
                if relocations or not thunk:
                    continue
                if image.data.startswith(thunk, pad + start - end) and ranges.boundary(target, start + len(thunk) - target):
                    return True
    return False


def run(map_path, note_path, objects):
    image = mcc.Image(mcc.DLL)
    if hashlib.sha256(image.data).hexdigest() != mcc.DIGEST:
        raise ValueError("Wrong MCC DLL")
    address, units = mcc.read_map(map_path)
    bodies = {address[n]: (n, u) for u, group in units.items() for n in group}
    bounds = unwind_info(image)
    ranges = Search(image)
    count = size = 0
    with tempfile.TemporaryDirectory() as temp:
        for target, label, va, info, state, cleanup in notes(note_path):
            name, unit = bodies[target]
            owner, _ = bodies[va]
            if label != destructor_label(name) or bounds.get(va) != info:
                raise ValueError(f"Wrong destructor label or unwind location for {target:x}")
            if owner not in units[unit]:
                raise ValueError(f"Missing owner or incomplete destructor at {target:x}")
            path = ((objects or Path(temp)) / unit).with_suffix(".obj")
            if objects is None and not path.exists():
                path.parent.mkdir(parents=True, exist_ok=True)
                mcc.compile_unit(mcc.SOURCE / unit, path)
            length = units[unit][name]
            if not ranges.boundary(target, length) and not adjacent_vcall(ranges, path, address, owner, target, length):
                raise ValueError(f"Incomplete destructor at {target:x}")
            verify(image, address, info, path, owner, name, state, cleanup, units[unit])
            size += units[unit][name]
            count += 1
    print(f"Verified {count} destructors ({size} bytes) via original C++ unwind actions")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--map", type=Path, default=mcc.VERSION / "map.txt")
    parser.add_argument("--notes", type=Path, help="Default to the comments in the selected map")
    parser.add_argument("--objects", type=Path)
    args = parser.parse_args()
    run(args.map, args.notes or args.map, args.objects)
