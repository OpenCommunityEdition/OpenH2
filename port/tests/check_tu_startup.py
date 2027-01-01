"""Local-only x86 replay of TU Debug startup and scenario tag loading."""

import argparse
import hashlib
import struct
from pathlib import Path

from tu_replay import STACK, TUReplay, require
from retail_inventory import SECTOR, disc_files, hash_extent, read_at
from test_tu_cache import BAD_CHECKSUM_SLOTS, cached_header, check_headers, header_cases


DISC_SHA256 = "126a09b037dfd64bcaf5a6f4d2ae4e184b1953b080518e773140870c0c941297"
# Pinned TU globals. The executable test never writes these for the game.
TAG_INSTANCES = 0xD6F400
CACHE_GLOBALS = 0xD6F408
SCENARIO_INDEX = 0x9BF018
GAME_GLOBALS = 0xD69720
SCENARIO = 0xD69724
SCENARIO_SIGNATURES = 0x89B6F8
CAMPAIGN_SCENARIO_NAMES = 0xA010B0
SCENARIO_VERIFICATION = 0xA00F90
OPEN_MAP = 0x1415DA0
NO_BSP = 0xFFFF
BSP_INDEX = 0x9BF01C
BSP_GLOBALS = 0xD69710
BSP_HEADER = CACHE_GLOBALS + 0x80C
NAME_OFFSETS = 0xD6FC18
PHYSICAL = 0x80061000
RESERVATION = 0x30E4000
NAME = STACK + 0x1000
HEADER = STACK + 0x2000
SLOTS = 0x1412D88
SIZES = (0xB400000, 0x20800000, 0x5000000, 0x5000000, 0x11800000, 0x11800000)


def check_failed_reservation():
    # Run the original assertion and stop at the entry to the halt routine.
    tu = TUReplay(run_display_assert=True)
    events = []

    def allocate(size, base, alignment, protection, *_):
        require((size, base, alignment, protection) == (RESERVATION, 0x61000, 0, 2), "reservation request")
        events.append("allocate")
        return 0

    def log(priority, fmt, *args):
        require(priority == 3, "expected TU error log")
        text = tu.string(fmt)
        if text == "%s at %s,#%d":
            prefix, file, line = tu.string(args[0]), tu.string(args[1]), args[2]
            if file == "probe":
                require(prefix == "### RUNTIME WARNING: " and line == 1, "wrong TU warning")
            else:
                require(prefix == "### ASSERTION FAILED: " and file.endswith("physical_memory_map.cpp")
                        and line == 173, "wrong TU reservation assertion")
        elif text == "  %s":
            require(tu.string(args[0]) == "initial physical allocation failed", "wrong TU assertion message")
        elif text == "%s":
            require(tu.string(args[0]).startswith("halo2  debug xbox "), "wrong TU assertion version")
        events.append(text)

    def dump(code, flags, count, arguments, *_):
        require((code, flags, count, arguments) == (0x73746B, 0, 0, 0), "TU stack dump")
        events.append("dump")

    def fatal(code, message, *_):
        require(code == 0xFFFFFFFF and tu.string(message) == "initial physical allocation failed",
                "TU fatal error")
        events.append("fatal")

    for name in ("system_debug_memory_internal", "write_protect_code", "rasterizer_preinitialize"):
        tu.service(name, lambda *_: None)
    tu.service("_XPhysicalAlloc@16", allocate)
    tu.service("is_debugger_present", lambda *_: 0)
    tu.service("error", log)
    tu.service("stack_walk", lambda levels, *_: events.append(("stack", levels)))
    tu.service("editor_save_progress", lambda *_: events.append("editor"))
    tu.service("call_fatal_error_callbacks", lambda *_: events.append("callbacks"))
    tu.service("_RaiseException@16", dump)
    tu.service("handle_fatal_error", fatal)
    tu.cpu.mem_write(NAME, b"probe\0")
    tu.run("display_assert", 0, NAME, 1, 0)
    require(events == ["", "%s", "%s at %s,#%d"], "TU warning should return without a dump")
    events.clear()
    tu.run("_main", stop=tu.target("main_halt_and_catch_fire"))
    require(events == ["allocate", "", ("stack", 1), "editor", "", "%s", "%s at %s,#%d", "  %s",
                       "callbacks", "dump", "fatal"], f"TU failed reservation sequence {events}")
    print("TU verified assertion 173 through a returning stack dump request to the halt routine")


def replay(stream, worker=None):
    import unicorn as uc

    tu = TUReplay()
    cpu, target, run, service = tu.cpu, tu.target, tu.run, tu.service
    words, write, string = tu.words, tu.write, tu.string
    files = disc_files(stream, stream.seek(0, 2))[1]
    caches = {name: read_at(stream, offset, SECTOR) for name, (offset, size) in files.items()
              if name.endswith(".map")}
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

    def read(slot, buffer, size, offset, category, priority, count, done):
        require(slot < len(slots), "unexpected utility handle")
        path = slots[slot]
        base, length = files[path]
        require(size and offset + size <= length, f"{path} read outside cache")
        if offset == 0:
            require(size == SECTOR, "slot header size")
            data = cached_header(path, caches[path])
            if slot == bad_slot:
                data = data[:0x144] + bytes([data[0x144] ^ 1]) + data[0x145:]
        else:
            if buffer >= PHYSICAL:
                require(buffer + size <= PHYSICAL + RESERVATION and
                        all(protections.get(page) == 4 for page in range(buffer & ~4095, buffer + size, 4096)),
                        f"{path} read into protected pages")
            requests.append((path, offset, size, buffer))
            data = worker(slots, slot, offset, size) if worker else read_at(stream, base + offset, size)
            if len(requests) == short_read:
                require(size >= 512, "short read smaller than a sector")
                size -= 512
                data = data[:size]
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
    digest_reads = []
    service("_XMemAlloc@8", lambda size, *_: STACK + 0x4000 if size == 124 else 0)

    def update_digest(addr, data, size, *_):
        digest_reads.append((data, size))
        digests[addr].update(cpu.mem_read(data, size))

    def free_digest(addr, *_):
        del digests[addr + 8]

    service("_XMemFree@8", free_digest)
    service("_XcSHAInit@4", lambda addr, *_: digests.update({addr: hashlib.sha1(usedforsecurity=False)}))
    service("_XcSHAUpdate@12", update_digest)
    service("_XcSHAFinal@8", lambda addr, out, *_: cpu.mem_write(out, digests[addr].digest()))

    # Observe game callbacks around the real TU switch, geometry fixup and unload.
    events = []
    active = NO_BSP

    def dispose_bsp(*_):
        nonlocal active
        events.append(("dispose", active))
        active = NO_BSP

    def start_bsp(*_):
        nonlocal active
        active = words(BSP_INDEX)[0] & 0xFFFF
        events.append(("start", active))

    service("geometry_cache_flush_tag", lambda tag, *_: events.append(("flush", tag)))
    service("game_get_active_structure_bsp_index", lambda *_: active)
    service("game_prepare_to_switch_structure_bsp", lambda index, *_: events.append(("prepare", index & 0xFFFF)))
    service("game_dispose_from_old_structure_bsp", dispose_bsp)
    service("game_initialize_for_new_structure_bsp", start_bsp)
    service("main_time_reset", lambda *_: events.append(("reset", active)))

    def check_bsps(path, instances, tag_count):
        nonlocal short_read
        count, references = words(words(SCENARIO)[0] + 0x210, 2)

        def unloaded():
            return (active == NO_BSP and words(BSP_INDEX)[0] & 0xFFFF == NO_BSP and
                    not words(BSP_HEADER)[0] and not any(words(BSP_GLOBALS, 4)))

        require(count and unloaded(), f"{path} initial BSP")
        previous = []

        def binding(tag):
            require((tag & 0xFFFF) < tag_count, "BSP tag outside table")
            instance = instances + (tag & 0xFFFF) * 16
            require(words(instance + 4)[0] == tag, "wrong BSP datum")
            return words(instance + 8)[0]

        events.clear()
        requests.clear()
        require(not run("scenario_switch_structure_bsp", count) and not events and not requests and
                len(errors) == 1 and "out of range" in errors[0], f"{path} accepted an invalid BSP")
        errors.clear()

        # A failed BSP read must not publish pointers.
        short_read = 1
        require(not run("scenario_structure_bsp_load", 0, references), f"{path} accepted a short BSP read")
        short_read = None
        require(len(requests) == 1 and unloaded() and not binding(words(references + 20)[0]) and
                len(errors) == 2 and "blocking read failed" in errors[0] and "failed to load structure bsp" in errors[1],
                f"{path} failure state {errors}")
        errors.clear()

        for index in [*range(count), NO_BSP]:
            events.clear()
            requests.clear()
            expected = [("prepare", index)]
            if active != NO_BSP:
                expected.append(("dispose", active))
                expected.extend(("flush", tag) for tag in previous)
            if index != NO_BSP:
                expected.append(("start", index))
            expected.append(("reset", index))

            require(run("scenario_switch_structure_bsp", index), f"{path} switch to {index} failed")
            require(events == expected and active == index, f"{path} BSP {index} callbacks {events}")
            require(not errors, f"{path} BSP {index} errors {errors}")
            if index == NO_BSP:
                require(not requests and unloaded() and
                        all(not binding(tag) for tag in previous), f"{path} BSP unload")
                break

            tree, collision, lightmap, bsp = words(BSP_GLOBALS, 4)
            offset, size, address, _, _, bsp_tag, _, light_tag = words(references + 68 * index, 8)
            require(requests == [(path, offset, (size + 511) & ~511, address)], f"{path} BSP read {index}")
            require(address == words(BSP_HEADER)[0] and bsp == words(address + 4)[0] == binding(bsp_tag) and
                    address <= bsp < address + size and tree == collision and address <= tree < address + size,
                    f"{path} BSP pointers {index}")
            current = [bsp_tag]
            if light_tag != 0xFFFFFFFF:
                current.append(light_tag)
                require(lightmap == words(address + 8)[0] == binding(light_tag) and address <= lightmap < address + size,
                        f"{path} lightmap {index}")
            else:
                require(not lightmap, "unexpected lightmap")
            require(all(not binding(tag) for tag in previous if tag not in current), "previous BSP still bound")
            previous = current
            events.clear()
            requests.clear()
            require(run("scenario_switch_structure_bsp", index) and not events and not requests and active == index,
                    f"{path} reloaded current BSP {index}")
        return count

    def check_slots(expected="111111"):
        require(dvd_reads == list(range(len(slots))), "expected one DVD comparison per cache slot")
        dvd_reads.clear()
        for i, path in enumerate(slots):
            header = cached_header(path, caches[path]) if expected[i] == "1" else bytes(SECTOR)
            require(cpu.mem_read(SLOTS + i * 0x804 + 4, SECTOR) == header, f"unexpected slot for {path}")

    def release_level():
        require(not digests and words(GAME_GLOBALS, 2) == (0, 0) and words(TAG_INSTANCES)[0] == 0 and
                words(SCENARIO_INDEX)[0] == 0xFFFFFFFF and words(OPEN_MAP)[0] == 0xFFFFFFFF, "level cleanup")
        require(cpu.mem_read(SCENARIO_VERIFICATION, 0x118) == bytes(0x118) and
                words(SCENARIO_VERIFICATION + 0x118)[0] == 0xFFFFFFFF and
                cpu.mem_read(SCENARIO_VERIFICATION + 0x11C, 3) == bytes(3), "scenario verification cleanup")
        require(cpu.mem_read(CACHE_GLOBALS, 1) == bytes(1) and words(CACHE_GLOBALS + 4)[0] == 0, "tag cache cleanup")
        run("physical_memory_stage_pop", 3)
        require(all(mode == 2 for mode in protections.values()), "level pages still writable")
        # Coalesce the emulator's page mappings after releasing this level's memory.
        cpu.mem_unmap(PHYSICAL, RESERVATION)
        cpu.mem_map(PHYSICAL, RESERVATION, uc.UC_PROT_READ)
        protections.clear()

    # Read the expected names and signatures from the pinned TU executable.
    # The disc supplies the input to the comparison, never its expected result.
    campaign = {string(pointer) for pointer in words(CAMPAIGN_SCENARIO_NAMES, 15)}
    signatures = {}
    for index in range(13):
        entry = SCENARIO_SIGNATURES + index * 0x118
        signatures[string(entry)] = bytes(cpu.mem_read(entry + 0x104, 20))
    require(len(campaign) == 15 and len(signatures) == 13 and campaign.isdisjoint(signatures),
            "unexpected TU scenario tables")

    def check_scenario(path, kind):
        nonlocal bsp_total
        header = caches[path]
        cpu.mem_write(NAME, header[0x1BC:0x2BC])
        name = string(NAME)
        require(name in (campaign if kind == 0 else signatures), f"{path} missing or repeated TU scenario")
        digest_reads.clear()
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
        bsp_total += check_bsps(path, instances, tag_count)
        # TU Debug normally ignores scenario failures. Check the result directly.
        require(not digests and string(SCENARIO_VERIFICATION) == name and
                words(SCENARIO_VERIFICATION + 0x118)[0] == 0xFFFFFFFF and
                cpu.mem_read(SCENARIO_VERIFICATION + 0x11C, 3) == bytes((kind != 0, 1, 0)),
                f"{path} unexpected scenario verification state")
        if kind == 0:
            campaign.remove(name)
            require(not digest_reads, f"{path} unexpected campaign digest")
        else:
            bsp_count, references = words(words(SCENARIO)[0] + 0x210, 2)
            _, size, address = words(references, 3)
            expected = [(dest, length) for _, length, dest in reads[:2]]
            require(bsp_count == 1 and digest_reads == [*expected, (address, size)],
                    f"{path} unexpected scenario digest ranges")
            require(cpu.mem_read(SCENARIO_VERIFICATION + 0x104, 20) == signatures.pop(name),
                    f"{path} TU scenario digest mismatch")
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
    for slot, expected in enumerate(BAD_CHECKSUM_SLOTS):
        bad_slot = slot
        run("tag_files_close")
        run("tag_files_open")
        check_slots(expected)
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
    bsp_total = 0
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
        entries += check_scenario(path, kind)
    run("physical_memory_stage_pop", 2)
    run("shell_dispose")
    run("physical_memory_stage_pop", 1)
    run("physical_memory_dispose")
    require(not allocated, "physical reservation still allocated")
    require(counts == [15, 12, 1] and not errors, "incomplete scenario replay")
    require(not campaign and not signatures, "unvisited TU scenarios")
    print("Matched 15 campaign names and 13 menu and multiplayer digests against TU")
    require(bsp_total == 78, "incomplete BSP replay")
    print(bsp_total, "BSPs loaded and unloaded")
    print(sum(counts), "scenarios loaded and unloaded,", entries, "tag entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    args = parser.parse_args()
    with args.image.open("rb") as stream:
        require(hash_extent(stream, 0, stream.seek(0, 2), hashlib.sha256())[0] == DISC_SHA256, "wrong retail ISO")
        check_failed_reservation()
        replay(stream)
