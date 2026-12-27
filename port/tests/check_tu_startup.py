"""Local-only x86 replay of TU Debug startup and scenario tag loading."""

import argparse
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "port/tools"), str(ROOT / "tools"), str(ROOT)]
import bootstrap
from retail_inventory import SECTOR, disc_files, hash_extent, read_at
from xbe import Xbe
from linker_map import LinkerMap
from test_tu_cache import check_headers, header_cases


DISC_SHA256 = "126a09b037dfd64bcaf5a6f4d2ae4e184b1953b080518e773140870c0c941297"
# Pinned TU globals. The executable test never writes these for the game.
TAG_INSTANCES = 0xD6F400
CACHE_GLOBALS = 0xD6F408
SCENARIO_INDEX = 0x9BF018
GAME_GLOBALS = 0xD69720
SCENARIO = 0xD69724
OPEN_MAP = 0x1415DA0
NAME_OFFSETS = 0xD6FC18
PHYSICAL = 0x80061000
RESERVATION = 0x30E4000
STACK = 0x4000000
NAME = STACK + 0x1000
HEADER = STACK + 0x2000
RETURN = STACK + 0x3000
SLOTS = 0x1412D88
SIZES = (0xB400000, 0x20800000, 0x5000000, 0x5000000, 0x11800000, 0x11800000)


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def replay(stream, xbe, linker_map):
    import unicorn as uc
    from unicorn import x86_const as x86

    text = xbe.section(".text")
    targets = {}
    for symbol in linker_map.symbols:
        if symbol.segment == 1 and symbol.function:
            name = symbol.name.split("@@")[0].lstrip("?")
            if name == "error" and symbol.name != "?error@@YAXW4e_error_priority@@PBDZZ":
                continue
            targets.setdefault(name, set()).add(text.va + symbol.offset)

    def target(name):
        address, = targets[name]
        return address

    files = disc_files(stream, stream.seek(0, 2))[1]
    caches = {name: read_at(stream, offset, SECTOR) for name, (offset, size) in files.items()
              if name.endswith(".map")}
    cpu = uc.Uc(uc.UC_ARCH_X86, uc.UC_MODE_32)
    cpu.mem_map(0, 4096)  # fs:[0] exception chain
    cpu.mem_map(xbe.base, (max(section.end for section in xbe.sections) - xbe.base + 4095) & ~4095)
    cpu.mem_write(xbe.base, xbe.data[:0x2000])
    for section in xbe.sections:
        cpu.mem_write(section.va, xbe.read(section.va, section.raw_size))
    cpu.mem_map(STACK, 0x100000)

    def words(address, count=1):
        return struct.unpack(f"<{count}I", cpu.mem_read(address, count * 4))

    def write(address, value):
        cpu.mem_write(address, struct.pack("<I", value))

    def string(address):
        return bytes(cpu.mem_read(address, 256)).split(b"\0", 1)[0].decode("ascii")

    def run(name, *args, stop=RETURN):
        start = target(name)
        sp = STACK + 0xF0000
        cpu.reg_write(x86.UC_X86_REG_ESP, sp)
        cpu.mem_write(sp, struct.pack(f"<{len(args)+1}I", RETURN, *args))
        try:
            cpu.emu_start(start, stop, timeout=30_000_000)
        except uc.UcError as exc:
            raise ValueError(f"TU {name} stopped at {cpu.reg_read(x86.UC_X86_REG_EIP):#x}: {exc}") from exc
        require(cpu.reg_read(x86.UC_X86_REG_EIP) == stop, f"TU {name} stopped at {cpu.reg_read(x86.UC_X86_REG_EIP):#x} before {stop:#x}")
        return cpu.reg_read(x86.UC_X86_REG_EAX) & 255

    def service(name, callback):
        address = target(name)
        pop = int(name.split("@")[1]) if "@" in name else 0

        def invoke(cpu, pc, size, _):
            sp = cpu.reg_read(x86.UC_X86_REG_ESP)
            caller, *args = words(sp, 9)
            result = callback(*args)
            if result is not None:
                cpu.reg_write(x86.UC_X86_REG_EAX, result)
            cpu.reg_write(x86.UC_X86_REG_ESP, sp + 4 + pop)
            cpu.reg_write(x86.UC_X86_REG_EIP, caller)

        cpu.hook_add(uc.UC_HOOK_CODE, invoke, begin=address, end=address)

    def fail(condition, file, line, *_):
        raise ValueError(f"TU assertion at {string(file)}:{line}: {string(condition)}")

    service("display_assert", fail)
    errors = []
    service("error", lambda level, message, *_: errors.append(string(message)))
    service("get_current_file_time", lambda out, *_: cpu.mem_write(out, bytes(8)))
    # Stop at the loop after shell startup. Isolate unrelated devices and services.
    for name in (
        "system_debug_memory_internal", "write_protect_code", "rasterizer_preinitialize",
        "cseries_initialize", "runtime_state_shell_initialize", "errors_initialize",
        "real_math_initialize", "async_initialize", "global_preferences_initialize",
        "font_initialize", "animation_cache_new", "game_state_initialize",
        "rasterizer_initialize", "input_initialize", "sound_initialize",
        "shell_platform_verify", "game_state_dispose", "sound_dispose", "input_dispose",
        "rasterizer_dispose", "animation_cache_delete", "real_math_dispose", "errors_dispose",
        "font_dispose", "async_dispose", "shell_platform_dispose",
        "runtime_state_shell_dispose", "cseries_dispose",
    ):
        service(name, lambda *_: None)
    service("shell_platform_initialize", lambda *_: 1)
    service("rasterizer_is_initialized", lambda *_: 1)
    service("get_current_language", lambda *_: 0)
    service("global_preferences_get_last_language", lambda *_: 0)  # preferences, English
    service("global_preferences_get_build_number", lambda *_: 9809)
    service("cached_map_files_delete", lambda *_: None)  # cached_map_files_delete, no old slots
    service("async_category_in_queue", lambda *_: 0)  # async_category_in_queue, synchronous reads

    protections = {}
    allocated = False

    def allocate(size, base, alignment, protection, *_):
        nonlocal allocated
        require(not allocated, "duplicate physical allocation")
        require((size, base, alignment, protection) == (RESERVATION, 0x61000, 0, 2), "physical reservation")
        cpu.mem_map(PHYSICAL, RESERVATION, uc.UC_PROT_READ)
        allocated = True
        return PHYSICAL

    def free(address, *_):
        nonlocal allocated
        require(allocated and address == PHYSICAL, "unexpected physical free")
        cpu.mem_unmap(PHYSICAL, RESERVATION)
        allocated = False

    def protect(address, size, mode, *_):
        end = address + size
        require(PHYSICAL <= address < end <= PHYSICAL + RESERVATION and mode in (2, 4), "page range")
        start = address & ~4095
        if all(protections.get(page, 2) == mode for page in range(start, end, 4096)):
            return
        cpu.mem_protect(start, ((end + 4095) & ~4095) - start, uc.UC_PROT_READ | (uc.UC_PROT_WRITE if mode == 4 else 0))
        for page in range(start, end, 4096):
            protections[page] = mode

    service("_XPhysicalAlloc@16", allocate)
    service("_XPhysicalProtect@12", protect)
    service("_XQueryMemoryProtect@4", lambda address, *_: protections.get(address & ~4095, 2))
    service("_XPhysicalFree@4", free)

    slots = ["maps/shared.map", "maps/single_player_shared.map", "maps/mainmenu.map", "maps/ascension.map",
             "maps/00a_introduction.map", "maps/01a_tutorial.map"]
    utility_paths = [f"{drive}:\\cache{i:03}.map" for i, drive in enumerate("zznnnn")]
    cold = True
    resized = []
    initialized = []
    dvd_reads = []
    requests = []
    short_read = bad_slot = None

    def create(path, permissions, disposition, flags, category, priority, handle, done):
        slot = utility_paths.index(string(path))
        write(handle, slot)
        cpu.mem_write(done, b"\1")

    def get_size(slot, out, category, priority, done, *_):
        write(out, 0 if cold else SIZES[slot])
        cpu.mem_write(done, b"\1")

    def resize(slot, size, category, priority, success, done, *_):
        require(cold and size == SIZES[slot], "unexpected utility file size")
        resized.append(slot)
        cpu.mem_write(success, b"\1")
        cpu.mem_write(done, b"\1")

    def initialize(slot, buffer, size, offset, category, priority, count, done):
        require(cold and slot in resized and size == SECTOR and not offset, "unexpected utility write")
        initialized.append(slot)
        write(count, size)
        cpu.mem_write(done, b"\1")

    def cached_header(path):
        name = ("d:\\" + path.replace("/", "\\")).encode()
        header = bytearray(caches[path])
        header[32:288] = name.ljust(256, b"\0")
        return bytes(header)

    def read(slot, buffer, size, offset, category, priority, count, done):
        require(slot < len(slots), "unexpected utility handle")
        path = slots[slot]
        base, length = files[path]
        require(size and offset + size <= length, f"{path} read outside cache")
        if offset == 0:
            require(size == SECTOR, "slot header size")
            data = cached_header(path)
            if slot == bad_slot:
                data = data[:0x144] + bytes([data[0x144] ^ 1]) + data[0x145:]
        else:
            if buffer >= PHYSICAL:
                require(buffer + size <= PHYSICAL + RESERVATION and
                        all(protections.get(page) == 4 for page in range(buffer & ~4095, buffer + size, 4096)),
                        f"{path} read into protected pages")
            requests.append((path, offset, size, buffer))
            if len(requests) == short_read:
                require(size >= 512, "short read smaller than a sector")
                size -= 512
            data = read_at(stream, base + offset, size)
        cpu.mem_write(buffer, data)
        write(count, size)
        cpu.mem_write(done, b"\1")

    def dvd_open(name, *_):
        path = string(name).replace("\\", "/")
        require(path.startswith("d:/"), f"unexpected DVD path {path}")
        return slots.index(path[3:]) + 1

    def dvd_read(handle, buffer, size, count, *_):
        require(1 <= handle <= len(slots) and size == SECTOR, "unexpected DVD read")
        dvd_reads.append(handle - 1)
        cpu.mem_write(buffer, caches[slots[handle - 1]])
        write(count, size)
        return 1

    service("async_create_file", create)
    service("async_get_file_size", get_size)
    service("async_set_file_size", resize)
    service("async_write_position", initialize)
    service("async_read_position", read)
    service("async_yield_until_done", lambda done, *_: require(cpu.mem_read(done, 1) == b"\1", "pending read"))
    service("_CreateFileA@28", dvd_open)
    service("_ReadFile@20", dvd_read)
    service("_CloseHandle@4", lambda *_: 1)

    # The TU digest service uses an ordinary SHA-1 context during loading.
    digests = {}
    service("_XMemAlloc@8", lambda size, *_: STACK + 0x4000 if size == 124 else 0)

    def free_digest(addr, *_):
        del digests[addr + 8]

    service("_XMemFree@8", free_digest)
    service("_XcSHAInit@4", lambda addr, *_: digests.update({addr: hashlib.sha1(usedforsecurity=False)}))
    service("_XcSHAUpdate@12", lambda addr, data, size, *_: digests[addr].update(cpu.mem_read(data, size)))

    def check_slots():
        require(dvd_reads == list(range(len(slots))), "expected one DVD comparison per cache slot")
        dvd_reads.clear()
        for i, path in enumerate(slots):
            require(cpu.mem_read(SLOTS + i * 0x804 + 4, SECTOR) == cached_header(path),
                    f"{path} rejected at startup")

    def release_level():
        require(not digests and words(GAME_GLOBALS, 2) == (0, 0) and words(TAG_INSTANCES)[0] == 0 and
                words(SCENARIO_INDEX)[0] == 0xFFFFFFFF and words(OPEN_MAP)[0] == 0xFFFFFFFF, "level cleanup")
        require(cpu.mem_read(CACHE_GLOBALS, 1) == bytes(1) and words(CACHE_GLOBALS + 4)[0] == 0, "tag cache cleanup")
        run("physical_memory_stage_pop", 3)
        require(all(mode == 2 for mode in protections.values()), "level pages still writable")
        # Coalesce the emulator's page mappings after releasing this level's memory.
        cpu.mem_unmap(PHYSICAL, RESERVATION)
        cpu.mem_map(PHYSICAL, RESERVATION, uc.UC_PROT_READ)
        protections.clear()

    def check_scenario(path):
        header = caches[path]
        cpu.mem_write(NAME, header[0x1BC:0x2BC])
        tags, table, data, total = struct.unpack_from("<4I", header, 0x10)
        count, strings, index_offset, string_offset = struct.unpack_from("<4I", header, 0x164)
        names, names_offset, names_size, offsets = struct.unpack_from("<4I", header, 0x2C0)
        reads = ((tags, table, PHYSICAL), (tags + table, data, PHYSICAL + total - data),
                 (index_offset, count * 4, 0x105C3B8), (string_offset, strings, 0xFFC3B8),
                 (names_offset, names_size, 0xD79A18), (offsets, names * 4, NAME_OFFSETS))
        requests.clear()
        run("physical_memory_stage_push", 3)
        require(run("scenario_load", NAME), f"scenario_load failed for {path}")
        require(requests == [(path, pos, (length + 511) & ~511, dest) for pos, length, dest in reads],
                f"unexpected reads for {path}")
        instances, scenario, globals_index, _, tag_count = words(PHYSICAL + 8, 5)
        require(tag_count == names and words(TAG_INSTANCES)[0] == instances and
                words(SCENARIO_INDEX)[0] == scenario, f"unpublished tag table for {path}")
        for index, group, address in ((scenario, b"scnr", SCENARIO), (globals_index, b"matg", GAME_GLOBALS)):
            require((index & 0xFFFF) < tag_count, f"{path} tag index out of range")
            entry = instances + (index & 0xFFFF) * 16
            require(PHYSICAL <= entry <= PHYSICAL + table - 16, f"{path} tag outside table")
            actual, identifier, base, size = words(entry, 4)
            require(actual == int.from_bytes(group, "big") and identifier == index and
                    words(address)[0] == base and PHYSICAL + total - data <= base < base + size <= PHYSICAL + total,
                    f"{path} incorrect {group!r} instance")
        run("scenario_unload")
        release_level()
        require(not errors, f"{path} logged {errors}")
        print(path, tag_count, "tag entries")
        return tag_count

    run("_main", stop=target("main_loop"))
    require(resized == initialized == list(range(len(slots))) and not dvd_reads, "cold cache initialization")
    print("TU initialized all six empty slots")
    run("tag_files_close")
    cold = False
    run("tag_files_open")
    check_slots()
    require(len(caches) == 30 and not errors, "unexpected startup or disc inventory")
    for path, header in sorted(caches.items()):
        cpu.mem_write(HEADER, header)
        cpu.mem_write(NAME, header[0x1BC:0x2BC])
        require(run("cache_file_header_verify_and_version", HEADER, NAME, 0), f"TU rejected {path}")
    require(check_headers(list(caches.values())) == ["1"] * len(caches), "desktop header mismatch")
    print("verified", len(caches), "headers")
    # Perturb only in-memory copies. The disc stays read-only.
    for slot in range(6):
        bad_slot = slot
        run("tag_files_close")
        run("tag_files_open")
        require(cpu.mem_read(SLOTS + slot * 0x804 + 4, SECTOR) == bytes(SECTOR),
                f"checksum mismatch retained in slot {slot}")
        require(dvd_reads == list(range(len(slots))), "missing DVD checksum comparison")
        dvd_reads.clear()
    bad_slot = None
    run("tag_files_close")
    run("tag_files_open")
    check_slots()
    print("All six warm slots rejected an incorrect checksum and recovered")

    require(not errors, f"startup logged {errors}")
    cpu.mem_write(NAME, b"test\0")
    for header, expected in header_cases():
        cpu.mem_write(HEADER, header)
        require(run("cache_file_header_verify_and_version", HEADER, NAME, 0) == expected,
                "TU header boundary changed")
        require(len(errors) == int(not expected), "unexpected TU header diagnostic")
        errors.clear()

    ui = slots[2]
    # Read an aligned sector through all four offset selectors with a campaign slot open.
    cpu.mem_write(NAME, caches[slots[4]][0x1BC:0x2BC])
    require(run("cache_file_open", NAME, HEADER), "campaign slot open")
    for selector, slot in enumerate((4, 2, 0, 1)):
        requests.clear()
        offset = (selector << 30) | SECTOR
        require(run("cache_file_blocking_read", 0xFFFFFFFF, offset, 512, HEADER), "shared read failed")
        path = slots[slot]
        require(requests == [(path, SECTOR, 512, HEADER)] and
                cpu.mem_read(HEADER, 512) == read_at(stream, files[path][0] + SECTOR, 512), "shared route")
    run("cache_file_close")
    print("TU selected the active, UI, multiplayer and campaign files")

    cpu.mem_write(NAME, caches[ui][0x1BC:0x2BC])
    require(run("cache_file_open", NAME, HEADER), "menu slot open")
    for short_read in (1, 2):
        requests.clear()
        loaded = run("string_id_load_strings", HEADER)
        require(loaded == (short_read == 2) and len(requests) == short_read, "TU short string read")
        require(len(errors) == 1 and "blocking read failed" in errors[0], "missing short read error")
        errors.clear()
    run("cache_file_close")
    short_read = None
    print("TU returned the index result on a short string ID data read")

    counts = [0, 0, 0]
    entries = 0
    run("physical_memory_stage_push", 2)
    for short_read in (5, 6):
        requests.clear()
        run("physical_memory_stage_push", 3)
        require(not run("scenario_load", NAME) and len(requests) == short_read, "short debug name read")
        require(len(errors) == 3 and "blocking read failed" in errors[0] and "failed to load tags" in errors[1]
                and "failed to load scenario" in errors[2], f"unexpected load failure {errors}")
        errors.clear()
        release_level()
    short_read = None
    print("TU rejected both short debug name reads and released the level")
    for path, header in sorted(caches.items()):
        kind = struct.unpack_from("<h", header, 0x140)[0]
        if kind > 2:
            continue
        if path not in slots:
            run("tag_files_close")
            slots[4 if kind == 0 else 3] = path
            run("tag_files_open")
            check_slots()
        counts[kind] += 1
        entries += check_scenario(path)
    run("physical_memory_stage_pop", 2)
    run("shell_dispose")
    run("physical_memory_stage_pop", 1)
    run("physical_memory_dispose")
    require(not allocated, "physical reservation still allocated")
    require(counts == [15, 12, 1] and not errors, "incomplete scenario replay")
    print(sum(counts), "scenarios loaded and unloaded,", entries, "tag entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    args = parser.parse_args()
    folder = ROOT / "config" / bootstrap.versions()["tu15_debug"]
    hashes = bootstrap.load_json(folder / "config.json")["sha256"]
    executable = ROOT / "orig/references/tu-1.5-debug/halo2debug.xbe"
    require(bootstrap.sha256(executable) == hashes["xbe"], "wrong TU Debug XBE")
    require(bootstrap.sha256(folder / "map.txt") == hashes["map"], "wrong TU Debug map")
    with args.image.open("rb") as stream:
        require(hash_extent(stream, 0, stream.seek(0, 2), hashlib.sha256())[0] == DISC_SHA256, "wrong retail ISO")
        replay(stream, Xbe(executable), LinkerMap(folder / "map.txt"))
