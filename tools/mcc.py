"""Compare the mapped part of MCC directly to the DLL, one /Gy function at a time."""

import collections
import difflib
import hashlib
import json
import os
import struct
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import capstone
import mcc_vista

from pe64_survey import Image, assertions_64, functions_of

VERSION = Path("versions/1.3248.0.0")
SOURCE = VERSION / "source"
DLL = Path("orig/halo2_win64_1.3248.0.0_Jul_13_2023_release/halo2_release.dll")
DIGEST = "65d823d4a05b4f84771ea79afff7ede852afe39dfeb5e73cce1422b6bd5e2abe"
BUILD = Path("build/mcc_release")


def read_map(path):
    addresses, units = {}, {}
    end = 0
    previous = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        va, size, unit, name = line.split()
        va = int(va, 16)
        # Linker folding can leave multiple references to one constant or one function.
        # Only the primary symbol can define code. Subsequent names are references.
        alias = size == "-" and (va, unit) == previous
        if name in addresses or (va < end and not alias):
            raise ValueError(f"Duplicate, overlapping or unordered map entry: {line}")
        addresses[name] = va
        if alias:
            continue
        if size == "-" and unit in ("d", "f"):
            previous = va, unit
            end = va + 1
        else:
            previous = va, "f"
            size = int(size)
            if size <= 0:
                raise ValueError(line)
            units.setdefault(unit, {})[name] = size
            end = va + size
    return addresses, units


def source_sizes(image):
    functions = functions_of(image)
    homes = collections.defaultdict(set)
    for start, _, path, _, _ in assertions_64(image, functions, homes):
        homes[start].add(path)
    # Inlined game headers and .inl files can be the only source evidence.
    # Leave functions with mixed original and external paths for manual review.
    return {start: sum(end - begin for begin, end in functions[start])
            for start, paths in homes.items()
            if all("/prjh2a2/original/source/" in path.lower().replace("\\", "/") for path in paths)}


def discovered_sizes(image):
    from mcc_hs import script_sizes
    from mcc_systems import system_sizes
    from mcc_vtables import vtable_sizes

    sizes = source_sizes(image)
    for table in (vtable_sizes(image, sizes), script_sizes(image), system_sizes(image)):
        for va, size in table.items():
            if sizes.setdefault(va, size) != size:
                raise ValueError(f"Conflicting method size at {va:#x}")
    return sizes


def inventory(cache=False):
    """Combine source, class, script, game system, map and call evidence by address."""
    from mcc_calls import call_sizes

    image = Image(DLL)
    if cache:
        # Only cache the expensive, map-independent survey. Every build reads the new map.
        key = hashlib.sha256(image.data)
        key.update(Path(__file__).read_bytes())
        from mcc_inventory import VISTA

        for filename in ("pe64_survey.py", "mcc_inventory.py", "mcc_vtables.py", "mcc_hs.py", "mcc_systems.py"):
            key.update(Path(__file__).with_name(filename).read_bytes())
        for filename in ("objects.json", "map.txt"):
            key.update((VISTA / filename).read_bytes())
        path = BUILD / f"inventory-{key.hexdigest()}.json"
        if path.is_file():
            sizes = dict(json.loads(path.read_text()))
        else:
            sizes = discovered_sizes(image)
            BUILD.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile("w", dir=BUILD, delete=False) as tmp:
                json.dump(list(sizes.items()), tmp)
            Path(tmp.name).replace(path)
    else:
        sizes = discovered_sizes(image)
    path = VERSION / "map.txt"
    addresses, units = read_map(path)
    ranges = {}
    for unit in units.values():
        for name, size in unit.items():
            sizes[addresses[name]] = size
            ranges[addresses[name]] = addresses[name] + size
    sizes.update(call_sizes(image, path.read_text(encoding="utf-8").splitlines(), ranges, sizes))
    return len(sizes), sum(sizes.values())


def relocation_addend(code, at, kind):
    # The object can reference a field before the symbol. The linked RVA or
    # absolute address is unsigned, but the displacement stored in COFF is signed.
    return struct.unpack_from("<q" if kind == 1 else "<i", code, at)[0]


def tls_range(image):
    """The linker may merge .tls into .rdata. The TLS directory still gives the template VAs."""
    rva, size = struct.unpack_from("<II", image.data, image.directories + 9 * 8)
    if not rva:
        return None
    at = image.offset(rva)
    if at is None or size < 40:
        raise ValueError("Invalid AMD64 TLS directory")
    start, end = struct.unpack_from("<QQ", image.data, at)
    if start >= end or image.offset(start - image.base) is None or image.offset(end - 1 - image.base) is None:
        raise ValueError("Invalid AMD64 TLS template")
    return start, end


def relocate(code, at, kind, target, address, base, *, tls=None):
    """Apply the AMD64 COFF relocation at offset 'at' in a single-function section."""
    if kind == 1:  # ADDR64
        fmt, value = "<Q", target
    elif kind == 3:  # ADDR32NB (image relative)
        fmt, value = "<I", target - base
    elif kind == 11:  # SECREL, supported only for symbols in the TLS template
        if tls is None or not tls[0] <= target < tls[1]:
            raise ValueError(f"SECREL target outside TLS: {target:#x}")
        fmt, value = "<I", target - tls[0]
    elif 4 <= kind <= 9:  # REL32 through REL32_5
        fmt, value = "<i", target - (address + at + kind)
    else:
        raise ValueError(f"unsupported AMD64 relocation {kind}")
    addend = relocation_addend(code, at, kind)
    struct.pack_into(fmt, code, at, value + addend)


def object_functions(path, wanted=None, *, literals=None):
    """Read only the mapped AMD64 COMDATs. Each /Gy code section must hold exactly one function."""
    data = path.read_bytes()
    machine, count, _, table, total, optional, _ = struct.unpack_from("<2H3I2H", data)
    if machine != 0x8664 or optional:
        raise ValueError(f"{path} is not an AMD64 object")
    strings = table + total * 18
    symbols, functions = {}, {}
    i = 0
    while i < total:
        raw, offset, section, kind, _, aux = struct.unpack_from("<8sIhH2B", data, table + i * 18)
        if raw[:4] == bytes(4):
            start = strings + int.from_bytes(raw[4:], "little")
            raw = data[start:data.index(0, start)]
        name = raw.rstrip(b"\0").decode("latin1")
        symbols[i] = name, section, offset
        if literals is not None and section > 0 and name.startswith(("??_C@", "__real@", "__xmm@", "__ymm@")):
            # MSVC gives each pooled literal its own initialized COMDAT.
            size, pos = struct.unpack_from("<II", data, 20 + (section - 1) * 40 + 16)
            if offset or not pos or not size or pos + size > len(data):
                raise ValueError(f"{name}: unsupported literal layout")
            literals[name] = data[pos:pos + size]
        if section > 0 and kind == 0x20:
            if section > count or section in functions or offset:
                raise ValueError(f"{name}: expected one function per section, compile with /Gy")
            functions[section] = name
        i += 1 + aux

    for section, name in functions.items():
        if wanted is not None and name not in wanted:
            continue
        size, raw, relocs, _, n, _, flags = struct.unpack_from("<4I2HI", data, 20 + (section - 1) * 40 + 16)
        if not raw or not flags & 0x20 or flags & 0x01000000:
            raise ValueError(f"{name}: unsupported code section")
        references = []
        for i in range(n):
            at, index, kind = struct.unpack_from("<IIH", data, relocs + i * 10)
            target, home, value = symbols[index]
            # Switch tables and their destinations have local COFF names such as
            # $LN36 that are reused across sections. Retain their offset in this one.
            references.append((at, kind, target, value if home == section else None))
        yield name, data[raw:raw + size], sorted(references)


def verify_literal(image, name, address, data):
    start = image.offset(address - image.base)
    if start is None or not image.data.startswith(data, start):
        raise ValueError(f"{name}: literal differs at {address:#x}")


def linked_functions(path, addresses, wanted, base, *, image=None):
    """Resolve labels from the compiler, and external references from the original's map."""
    literals = {} if image is not None else None
    for name, raw, references in object_functions(path, wanted, literals=literals):
        code = bytearray(raw)
        for at, kind, target, local in references:
            if local is not None:
                va = addresses[name] + local
            elif target == "__ImageBase":
                va = base
            elif target in addresses:
                va = addresses[target]
                if literals and target in literals:
                    verify_literal(image, target, va, literals.pop(target))
            else:
                raise ValueError(f"{name}: unmapped reference to {target}")
            tls = tls_range(image) if kind == 11 and image is not None else None
            relocate(code, at, kind, va, addresses[name], base, tls=tls)
        yield name, bytes(code)


def compile_unit(source, output, *, stdout=None):
    default = "build/compilers/vc141-14.16.27051/bin/cl.exe" if os.name == "nt" else BUILD / "wibo-27051/cl.exe"
    compiler = Path(os.environ.get("MCC_CL", default)).resolve()
    if not compiler.is_file():
        raise SystemExit(f"{compiler} is missing. See docs/mcc_2023.md for MCC setup.")
    command = [str(compiler)]
    env = os.environ.copy()
    if os.name != "nt":
        command.insert(0, env.get("MCC_RUNNER", "build/tools/wibo"))
        if Path(command[0]).name == "wibo":
            env["WIBO_PATH"] = str(compiler.parent)
        temp = str(output.parent.resolve())
        env.update(TMPDIR=temp, TMP=temp, TEMP=temp)
    subprocess.run([*command, "/nologo", "/c", "/O2", "/std:c++17", "/EHsc", "/Gy", "/Zc:inline", "/fp:precise",
                    *mcc_vista.include_options(source, output.parent, VERSION), f"/I{SOURCE}",
                    f"/Fo{output}", str(source)], env=env, check=True, stdout=stdout)


def disassemble(code, address):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.skipdata = True
    return [f"{bytes(ins.bytes).hex(' '):30} {ins.mnemonic} {ins.op_str}" for ins in md.disasm(code, address)]


def compare(source=None, unit=None, names=(), asm=False, show_all=False):
    addresses, units = read_map(VERSION / "map.txt")
    if not DLL.is_file():
        raise SystemExit(f"MCC requires {DLL}")
    image = Image(DLL)
    if hashlib.sha256(image.data).hexdigest() != DIGEST:
        raise SystemExit(f"Unexpected SHA-256 for {DLL}")
    override = source if unit else None
    unit = unit or source
    selected = units
    if unit:
        unit = Path(unit).as_posix().removeprefix(SOURCE.as_posix() + "/")
        if unit not in units:
            raise SystemExit(f"{unit} is absent from the MCC map")
        selected = {unit: units[unit]}

    BUILD.mkdir(parents=True, exist_ok=True)

    def build_unit(unit):
        source = Path(override) if override else SOURCE / unit
        with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
            obj = Path(tmp) / "base.obj"
            compile_unit(source, obj)
            return dict(linked_functions(obj, addresses, selected[unit], image.base, image=image))

    # Isolate compiler temp files and compare in map order regardless of job completion order.
    compiled_units = {}
    if not asm:
        workers = max(1, min(len(selected), int(os.environ.get("MCC_JOBS", 4))))
        with ThreadPoolExecutor(max_workers=workers) as pool:
            compiled_units = dict(zip(selected, pool.map(build_unit, selected)))

    total = matches = matched_size = 0
    for unit, functions in selected.items():
        compiled = compiled_units.get(unit, {})
        for name, size in functions.items():
            if names and not any(n in name for n in names):
                continue
            total += 1
            va = addresses[name]
            start = image.offset(va - image.base)
            if start is None or image.offset(va + size - 1 - image.base) != start + size - 1:
                raise ValueError(f"{name}: outside image")
            original = image.data[start:start + size]
            if asm:
                print(f"\n=== {name} at {va:#x}", *disassemble(original, va), sep="\n")
                continue
            other = compiled.get(name, b"")
            if original == other:
                matches += 1
                matched_size += size
                if names or show_all:
                    print(f"  exact  {size:5}  {name}")
            else:
                print(f"  {'differs' if other else 'missing'}  {size:5}  {name}")
            if show_all or (names and original != other):
                left, right = disassemble(original, va), disassemble(other, va)
                if show_all and original == other:
                    print(*left, sep="\n")
                else:
                    print(*difflib.unified_diff(left, right, "DLL", "compiled", lineterm=""), sep="\n")
    if not total:
        raise SystemExit("No matching MCC functions")
    if not asm:
        print(f"{matches} / {total} mapped functions match ({matched_size:,} bytes)")
    return matches, total, matched_size
