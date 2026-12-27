"""Run isolated calls in the pinned local TU 1.5 Debug executable."""

import struct
import sys
from pathlib import Path

import unicorn as uc
from unicorn import x86_const as x86

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "port/tools"), str(ROOT / "tools"), str(ROOT)]
import bootstrap
from xbe import Xbe
from linker_map import LinkerMap


STACK = 0x4000000
RETURN = STACK + 0x3000


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


class TUReplay:
    def __init__(self, *, run_display_assert=False):
        folder = ROOT / "config" / bootstrap.versions()["tu15_debug"]
        hashes = bootstrap.load_json(folder / "config.json")["sha256"]
        executable = ROOT / "orig/references/tu-1.5-debug/halo2debug.xbe"
        require(bootstrap.sha256(executable) == hashes["xbe"], "wrong TU Debug XBE")
        require(bootstrap.sha256(folder / "map.txt") == hashes["map"], "wrong TU Debug map")
        xbe = Xbe(executable)
        linker_map = LinkerMap(folder / "map.txt")
        sections = {1: xbe.section(".text"), 5: xbe.section("DSOUND")}
        self.targets = {}
        for symbol in linker_map.symbols:
            # DSOUND repeats runtime symbols from .text. Only expose its device entry points.
            if symbol.segment == 5 and not symbol.name.startswith(("_DirectSound", "_IDirectSound")):
                continue
            if symbol.segment in sections and symbol.function:
                name = symbol.name.split("@@")[0].lstrip("?")
                # The compiler reuses static initializer names across objects.
                if name.startswith("_$E"):
                    name = f"{symbol.object}:{name}"
                if name == "error" and symbol.name != "?error@@YAXW4e_error_priority@@PBDZZ":
                    continue
                self.targets.setdefault(name, set()).add(sections[symbol.segment].va + symbol.offset)

        self.cpu = cpu = uc.Uc(uc.UC_ARCH_X86, uc.UC_MODE_32)
        cpu.mem_map(0, 4096)  # fs:[0] exception chain
        cpu.mem_map(xbe.base, (max(section.end for section in xbe.sections) - xbe.base + 4095) & ~4095)
        cpu.mem_write(xbe.base, xbe.data[:0x2000])
        for section in xbe.sections:
            cpu.mem_write(section.va, xbe.read(section.va, section.raw_size))
        cpu.mem_map(STACK, 0x100000)

        if not run_display_assert:
            self.service("display_assert", self.fail)

    def target(self, name):
        address, = self.targets[name]
        return address

    def words(self, address, count=1):
        return struct.unpack(f"<{count}I", self.cpu.mem_read(address, count * 4))

    def write(self, address, value):
        self.cpu.mem_write(address, struct.pack("<I", value))

    def string(self, address):
        return bytes(self.cpu.mem_read(address, 256)).split(b"\0", 1)[0].decode("ascii")

    def run(self, name, *args, offset=0, stop=RETURN, instruction_limit=0):
        cpu = self.cpu
        start = self.target(name) + offset
        sp = STACK + 0xF0000
        cpu.reg_write(x86.UC_X86_REG_ESP, sp)
        cpu.mem_write(sp, struct.pack(f"<{len(args)+1}I", RETURN, *args))
        try:
            # Avoid starting a watchdog thread for each short, instruction-bounded call.
            if instruction_limit:
                cpu.emu_start(start, stop, count=instruction_limit)
            else:
                cpu.emu_start(start, stop, timeout=30_000_000)
        except uc.UcError as exc:
            raise ValueError(f"TU {name} stopped at {cpu.reg_read(x86.UC_X86_REG_EIP):#x}: {exc}") from exc
        pc = cpu.reg_read(x86.UC_X86_REG_EIP)
        require(pc == stop, f"TU {name} stopped at {pc:#x} before {stop:#x}")
        return cpu.reg_read(x86.UC_X86_REG_EAX) & 255

    def service(self, name, callback, *, pop=0):
        address = self.target(name)
        if name.startswith("_") and "@" in name:
            pop = int(name.split("@")[1])

        def invoke(cpu, pc, size, _):
            sp = cpu.reg_read(x86.UC_X86_REG_ESP)
            caller, *args = self.words(sp, 9)
            result = callback(*args)
            if result is not None:
                cpu.reg_write(x86.UC_X86_REG_EAX, result)
            cpu.reg_write(x86.UC_X86_REG_ESP, sp + 4 + pop)
            cpu.reg_write(x86.UC_X86_REG_EIP, caller)

        self.cpu.hook_add(uc.UC_HOOK_CODE, invoke, begin=address, end=address)

    def fail(self, condition, file, line, *_):
        raise ValueError(f"TU assertion at {self.string(file)}:{line}: {self.string(condition)}")
