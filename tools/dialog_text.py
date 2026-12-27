"""Extract TU 1.5 UI strings that VC7.1 placed in the instruction stream.

The English cases push two literal pointers. Other languages build two
arrays of UTF-16 code units on the stack. Read just those initializers;
the language selection and dialog behaviour belong in the C++ source.
"""

import re
import struct

import capstone


LANGUAGES = ("JAPANESE", "GERMAN", "FRENCH", "SPANISH", "ITALIAN", "KOREAN", "TRADITIONAL_CHINESE")
STORE = re.compile(r"word ptr \[ebp - (0x[0-9a-f]+|\d+)\], (\w+)")
ADDRESS = re.compile(r"eax, \[ebp - (0x[0-9a-f]+|\d+)\]")


def cases(code, start):
    """The seven dec eax / je pairs test language values 1 through 7 in order."""
    for language in LANGUAGES:
        size, op, arg = code.get(start, (0, "", ""))
        if (op, arg) != ("dec", "eax"):
            raise ValueError(f"expected language index at {start:#x}")
        start += size
        size, op, arg = code.get(start, (0, "", ""))
        if op != "je":
            raise ValueError(f"expected language branch at {start:#x}")
        yield language, int(arg, 0)
        start += size
    yield "ENGLISH", start


def initializer(code, start, setter, pending):
    """Return the two arguments to set_title_and_message and all local word initializers."""
    # Both callbacks clear ESI before the language switch. VC7.1 also loads repeated
    # characters with push imm / pop reg and shares tails among several languages.
    registers = {"esi": 0}
    words = {}
    stack = []
    visited = set()
    condition = None
    address = start
    while address in code and address not in visited:
        visited.add(address)
        size, op, arg = code[address]
        following = address + size
        if op == "push":
            stack.append(registers[arg] if arg in registers else int(arg, 0))
        elif op == "pop" and stack:
            registers[arg] = stack.pop()
        elif op == "lea" and (m := ADDRESS.fullmatch(arg)):
            registers["eax"] = -int(m[1], 0)
        elif op in ("mov", "and") and (m := STORE.fullmatch(arg)):
            value = registers["e" + m[2]] if m[2].isalpha() else int(m[2], 0)
            if (op == "and" and value) or not 0 <= value <= 0xffff:
                raise ValueError(f"unexpected word initializer at {address:#x}")
            words[-int(m[1], 0)] = value
        elif op == "test" and arg == "bl, bl":
            condition = pending
        elif op == "je" and condition is not None:
            if not condition:
                following = int(arg, 0)
            condition = None
        elif op == "jmp":
            following = int(arg, 0)
        elif op == "mov" and arg in ("ecx, edi", "ecx, dword ptr [ebp + 8]"):
            pass  # load the dialog receiver
        elif op == "call" and int(arg, 0) == setter and len(stack) == 2:
            return stack[1], stack[0], words
        else:
            raise ValueError(f"unexpected dialog instruction at {address:#x}: {op} {arg}")
        address = following
    raise ValueError(f"invalid dialog branch to {address:#x}")


def string_value(xbe, address, words):
    """Produce a literal or array initializer. Neither form copies text into the source tree."""
    rdata = xbe.section(".rdata")
    if address % 2:
        raise ValueError(f"unaligned dialog text at {address:#x}")
    values = []
    for offset in range(address, address + 2 * 256, 2):
        if address < 0:
            value = words.get(offset)
        elif rdata.va <= offset <= rdata.raw_end - 2:
            value, = struct.unpack("<H", xbe.read(offset, 2))
        else:
            value = None
        if value is None:
            break
        if not value:
            if address >= 0:
                return 'L"' + "".join(f"\\x{v:04x}" for v in values) + '"'
            values.append(0)
            if words.get(offset + 2) != 0:
                raise ValueError(f"missing second dialog terminator at {offset + 2:#x}")
            values.append(0)
            return "{ " + ", ".join(f"0x{v:04x}" for v in values) + " }"
        values.append(value)
    raise ValueError(f"incomplete dialog text at {address:#x}")


def extract(xbe, symbols, dialogs):
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    setter = symbols[dialogs["setter"]]["address"]
    values = {}
    for entry in dialogs["callbacks"]:
        function = symbols[entry["symbol"]]
        start = function["address"]
        data = xbe.read(start, function["size"])
        code = {a: (size, op, arg) for a, size, op, arg in decoder.disasm_lite(data, start)}
        for switch in entry["switches"]:
            for language, target in cases(code, start + int(switch["offset"], 0)):
                for index, name in enumerate(switch["messages"]):
                    title, message, words = initializer(code, target, setter, bool(index))
                    key = "MATCHMAKING_TITLE_" + language
                    value = string_value(xbe, title, words)
                    if values.setdefault(key, value) != value:
                        raise ValueError(f"conflicting titles for {language} at {target:#x}")
                    values[name + "_" + language] = string_value(xbe, message, words)
    for name, symbol in dialogs.get("tables", {}).items():
        table = symbols[symbol]
        data = xbe.section(".data")
        if table["size"] != 9 * 4 or table.get("section") != ".data" or \
                not data.va <= table["address"] <= data.raw_end - table["size"]:
            raise ValueError(f"expected nine language pointers for {symbol}")
        pointers = struct.unpack("<9I", xbe.read(table["address"], table["size"]))
        strings = [string_value(xbe, p, {}) for p in pointers]
        values[name] = "{ \\\n\t" + ", \\\n\t".join(strings) + " }"
    return "".join(f"#define {key} {value}\n" for key, value in values.items())
