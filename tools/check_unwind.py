#!/usr/bin/env python3
"""Compare VC7.1 C++ unwind tables and cleanup code with the Xbox executable.

  python tools/check_unwind.py -v tu15_debug

The ordinary report checks each ten-byte handler. The compiler puts the code
for destroying locals before that handler, under labels rather than function
names. This check uses the compiler's unwind records to find those labels.
"""

import argparse
import struct
import sys
from pathlib import Path

import capstone
from capstone.x86_const import (
    X86_OP_MEM, X86_REG_AH, X86_REG_AL, X86_REG_AX, X86_REG_EAX,
    X86_REG_ESP, X86_REG_FS, X86_REG_SP, X86_REG_SS,
)

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import bootstrap  # noqa: E402
from name_statics import Compiled  # noqa: E402
from split import DIR32, REL32  # noqa: E402
from verify_matches import TU_VERSION, check_function, load_addresses, original_xbe, unique_definitions  # noqa: E402

HANDLER = "__ehhandler$"
FUNC_INFO = struct.Struct("<IiIIIII")
STATE = struct.Struct("<iI")
DECODER = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
DECODER.detail = True


def has_inline_registration(code, handler_push):
    """Follow the VC7.1 prologue from entry to publication of its SEH record."""
    pushes = 0
    loaded_previous = False
    for instruction in DECODER.disasm(code, 0):
        op, operands = instruction.mnemonic, instruction.op_str
        if op == "mov" and operands == "dword ptr fs:[0], esp":
            return pushes == 3
        if op == "mov" and operands == "eax, dword ptr fs:[0]":
            loaded_previous = True
            continue
        if op == "push":
            # The record is pushed in order: initial state, handler, previous
            # record. The compiler can schedule the chain load around the pushes.
            if instruction.address == handler_push:
                if pushes != 1 or instruction.size != 5:
                    return False
            elif pushes == 0:
                if operands != "-1" or instruction.operands[0].size != 4:
                    continue  # Frame setup can push registers before the record.
            elif pushes != 2 or operands != "eax" or not loaded_previous:
                return False
            pushes += 1
            continue

        # Permit stack alignment and scheduled arithmetic/loads without
        # following branches or allowing changes to a record under construction.
        if op not in ("add", "and", "cmp", "imul", "lea", "mov", "nop", "sub", "test", "xor", "xorps"):
            return False
        _, written = instruction.regs_access()
        if any(reg in written for reg in (X86_REG_EAX, X86_REG_AX, X86_REG_AH, X86_REG_AL)):
            loaded_previous = False
        if X86_REG_FS in written or X86_REG_SS in written:
            return False
        if pushes and (X86_REG_ESP in written or X86_REG_SP in written):
            return False
        if any(operand.type == X86_OP_MEM and operand.access & capstone.CS_AC_WRITE
               and (pushes or operand.mem.segment == X86_REG_FS) for operand in instruction.operands):
            return False
    return False


def check_parent(xbe, obj, parent, entry, local, handler, address, addresses, folded):
    """Verify inline SEH registration or the parent's call to __EH_prolog."""
    def refers_to_handler(symbol):
        if symbol == handler:
            return True
        if not symbol or symbol.name != addresses.aliases.get(handler.name):
            return False
        return addresses.resolve(symbol.name, local, symbol, folded) == address

    section = obj.coff.sections[parent.section - 1]
    end = obj.end(parent)
    references = [(at, kind) for at, index, kind in section.relocations
                  if parent.value <= at < end and 0 <= index < len(obj.coff.symbols)
                  and refers_to_handler(obj.coff.symbols[index])]
    if len(references) != 1 or references[0][1] != DIR32:
        raise ValueError("expected one handler pointer in the parent")
    offset = references[0][0] - parent.value
    compiled_size = min(end, len(section.data)) - parent.value
    linked_size = entry["size"]
    size = min(compiled_size, linked_size)
    text = xbe.section(".text")
    if not 1 <= offset <= size - 4 or not text.va <= entry["address"] <= text.raw_end - linked_size:
        raise ValueError("handler pointer outside the parent")
    operand = parent.value + offset
    opcode = section.data[operand - 1]
    if offset == 1 and opcode == 0xB8:
        calls = [obj.coff.symbols[index] for at, index, kind in section.relocations
                 if at == operand + 5 and kind == REL32 and 0 <= index < len(obj.coff.symbols)]
        if size < 10 or len(calls) != 1 or not calls[0] or calls[0].name != "__EH_prolog" or \
                section.data[operand + 4:operand + 9] != b"\xe8\0\0\0\0":
            raise ValueError("expected a call to __EH_prolog")
        call, delta = struct.unpack("<Bi", xbe.read(entry["address"] + 5, 5))
        if call != 0xE8 or entry["address"] + 10 + delta != addresses.resolve("__EH_prolog", {}, calls[0]):
            raise ValueError("linked parent calls a different prologue")
    else:
        compiled = section.data[parent.value:end]
        if opcode != 0x68 or not has_inline_registration(compiled, offset - 1):
            raise ValueError("compiled parent has no straight-line handler installation")
        linked = xbe.read(entry["address"], linked_size)
        if not has_inline_registration(linked, offset - 1):
            raise ValueError("linked parent has no straight-line handler installation")
    linked = xbe.read(entry["address"] + offset - 1, 5)
    if section.data[operand:operand + 4] != bytes(4) or linked != struct.pack("<BI", opcode, address):
        raise ValueError("the parent installs a different handler")


def check_table(xbe, obj, handler, address, aliases):
    """In these objects each .xdata$x contains an unwind map followed by its FuncInfo."""
    text = obj.coff.sections[handler.section - 1]
    tail = sorted((at - handler.value, index, kind) for at, index, kind in text.relocations if at >= handler.value)
    if text.name != ".text" or address - handler.value < xbe.section(".text").va or \
            text.data[handler.value:] != b"\xb8\0\0\0\0\xe9\0\0\0\0" or \
            [(at, kind) for at, _, kind in tail] != [(1, DIR32), (6, REL32)]:
        raise ValueError("expected a ten-byte VC7.1 handler at the end of its section")
    info, frame = (obj.coff.symbols[index] for _, index, _ in tail)
    expected = "__ehfuncinfo$" + handler.name.removeprefix(HANDLER)
    if aliases.get(expected) == info.name:
        # folded.py redirects the pointer. Check this object's own metadata
        # against the shared linked copy, including its own cleanup offsets.
        definitions = [s for s in obj.variables() if s.name == expected]
        if len(definitions) != 1:
            raise ValueError("missing or ambiguous folded FuncInfo definition")
        info, = definitions
    if frame.name != "___CxxFrameHandler" or not 0 < info.section <= len(obj.coff.sections) or info.name != expected:
        raise ValueError("unexpected frame handler or FuncInfo definition")
    section = obj.coff.sections[info.section - 1]
    if section.name != ".xdata$x" or info.value + FUNC_INFO.size != len(section.data):
        raise ValueError("unsupported FuncInfo layout")
    data = bytearray(section.data)
    magic, count, unwind, tries, catch_map, ip_count, ip_map = FUNC_INFO.unpack_from(data, info.value)
    if magic != 0x19930520 or count <= 0 or count * STATE.size != info.value or \
            any((unwind, tries, catch_map, ip_count, ip_map)):
        raise ValueError("expected a VC7.1 unwind map without catch or IP tables")

    table, = struct.unpack("<I", xbe.read(address + 1, 4))
    start = table - info.value
    rdata = xbe.section(".rdata")
    if not rdata.va <= start <= rdata.raw_end - len(data):
        raise ValueError("unwind data outside file-backed .rdata")
    fields = {}
    for at, index, kind in section.relocations:
        if kind != DIR32 or at in fields or not 0 <= index < len(obj.coff.symbols) or obj.coff.symbols[index] is None:
            raise ValueError(f"invalid unwind relocation at +{at:#x}")
        fields[at] = obj.coff.symbols[index]
    pointer = fields.pop(info.value + 8, None)
    if not pointer or pointer.section != info.section or pointer.value:
        raise ValueError("FuncInfo does not refer to the start of its unwind map")
    struct.pack_into("<I", data, info.value + 8, start)

    actions = {}
    for i in range(count):
        at = i * STATE.size
        previous, addend = STATE.unpack_from(data, at)
        if not -1 <= previous < i or addend:
            raise ValueError(f"invalid predecessor or action addend in state {i}")
        action = fields.pop(at + 4, None)
        if action:
            if action.section != handler.section or not action.name.startswith("$L") or action.value >= handler.value:
                raise ValueError(f"state {i} has no local cleanup label before the handler")
            actions[action.value] = action
            struct.pack_into("<I", data, at + 4, address - handler.value + action.value)
    if fields or 0 not in actions or obj.end(actions[0]) != handler.value:
        raise ValueError("cleanup labels or relocations do not account for the section")
    if data != xbe.read(start, len(data)):
        raise ValueError("linked FuncInfo or unwind states differ")
    return actions


def check_handler(xbe, obj, functions, name, local, addresses, mappings, folded, base_names=None):
    base_names = base_names or {}
    parent_name = name.removeprefix(HANDLER)
    handler = functions.get(base_names.get(name, name))
    parent = functions.get(base_names.get(parent_name, parent_name))
    if not handler or not parent or parent_name not in local:
        raise ValueError("missing handler or parent in this object")
    entry = local[name]
    address = entry["address"]
    check_parent(xbe, obj, parent, local[parent_name], local, handler, address, addresses, folded)
    check_function(xbe, obj, handler, entry, local, addresses, mappings, folded)
    actions = check_table(xbe, obj, handler, address, addresses.aliases)
    # The linker moves the complete .text$x contribution together. Compare
    # everything from its first action through the byte before the thunk.
    block = {"address": address - handler.value, "size": handler.value}
    count = check_function(xbe, obj, actions[0], block, local, addresses, mappings, folded)
    return len(actions), handler.value, count


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", default=TU_VERSION, help="only the TU1.5 Debug XBE is supported")
    args = parser.parse_args()
    bootstrap.select(args.version)
    xbe = original_xbe()
    generation = bootstrap.split_generation()
    units, addresses = load_addresses()
    project = bootstrap.comparison_project(units)
    total = passed = actions = size = relocations = 0
    for unit in project["units"]:
        target = unit["target_path"].removeprefix("target/")
        local = units[target]
        names = [n for n, entry in local.items() if n.startswith(HANDLER) and "section" not in entry]
        if not names:
            continue
        total += len(names)
        path = bootstrap.BUILD_DIR / unit.get("base_path", "")
        if not path.is_file():
            print(f"{target}: {len(names)} handlers without a compiled object")
            continue
        obj = Compiled(path)
        functions = unique_definitions(obj.functions())
        folded = addresses.folded_locals(obj, local)
        base_names = unit.get("symbol_mappings", {})
        mapping = {base: target for target, base in base_names.items()}
        for name in names:
            try:
                number, length, count = check_handler(xbe, obj, functions, name, local, addresses, mapping, folded, base_names)
            except ValueError as error:
                print(f"{target}: {name}: {error}")
                continue
            passed += 1
            actions += number
            size += length
            relocations += count
    if generation != bootstrap.split_generation():
        raise SystemExit(f"{args.version}: the split changed during comparison. Rerun after bootstrap.py finishes.")
    print(f"{passed} of {total} C++ handlers with matching unwind tables and cleanup code")
    print(f"{actions} cleanup routines, {size} bytes and {relocations} code relocations verified")
    return passed != total


if __name__ == "__main__":
    sys.exit(main())
