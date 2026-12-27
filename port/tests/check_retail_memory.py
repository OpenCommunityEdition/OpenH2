"""Replay shell control flow and memory operations in the pinned, local Shipping XBE."""

import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_retail_build import retail_cpu


def check(image):
    cpu = retail_cpu(image)
    from unicorn import x86_const as x86

    # player_profile_get_by_name probes a 0x4104-byte frame for the index list.
    stack = 0x1001000
    cpu.mem_map(stack - 0x6000, 0x7000)

    def words(address, count):
        return struct.unpack(f"<{count}I", cpu.mem_read(address, count * 4))

    def run(start, stop, *arguments, limit=128, stack_pointer=stack):
        # Each slice ends before an external operation. Inspect the actual
        # x86 stack arguments without substituting an Xbox implementation.
        cpu.reg_write(x86.UC_X86_REG_ESP, stack_pointer)
        cpu.emu_start(start, stop, count=limit)
        if cpu.reg_read(x86.UC_X86_REG_EIP) != stop:
            raise ValueError(f"Shipping did not reach {stop:#x} from {start:#x}")
        if arguments:
            observed = words(cpu.reg_read(x86.UC_X86_REG_ESP), len(arguments))
            if observed != arguments:
                raise ValueError(f"{stop:#x} expected {arguments}, observed {observed}")

    def calls(address, targets):
        # A previous slice may have translated through the new stop address.
        cpu.ctl_flush_tb()
        for target in targets:
            run(address, target, address + 5)
            address += 5

    def stage(index, low, high):
        current = words(0x4E6420, 1)[0]
        bounds = words(0x4E642C + index * 4, 1)[0], words(0x4E6440 + index * 4, 1)[0]
        if current != index or bounds != (low, high):
            raise ValueError(f"Unexpected Shipping stage {current} with bounds {bounds}")

    low, high = 0x61000, 0x3145000
    run(0x12B400, 0x12B43E, high - low, low, 0, 4)
    stage(0, low, high)
    run(0x1219A, 0x121C9)
    stage(1, low, high)

    # Stop at each callee and check the return address. Only a successful
    # shell enters main_loop and then shell_dispose. Both paths release memory.
    run(0x121C9, 0x12000, 0x121CE)
    cpu.reg_write(x86.UC_X86_REG_EAX, 0)
    run(0x121CE, 0x121DC)
    cpu.reg_write(x86.UC_X86_REG_EAX, 1)
    run(0x121CE, 0x12B690, 0x121D7)
    run(0x121D7, 0x12080, 0x121DC)

    # Worker, preferences, fonts, tag files, animation, game state and video.
    calls(0x12040, (0x120A90, 0x121350, 0x121FC0, 0x2136C0, 0x123180, 0x123B30, 0x12560))

    # game_state_allocate_buffer and the separate CPU and GPU protections.
    run(0x123B40, 0x123B54)
    high -= 0x3FE000
    state = high | 0x80000000
    run(0x214F10, 0x214F5B, state, 0x3FE000, 4)
    stage(1, low, high)
    # Supply the allocation result and skip the two asynchronous file opens.
    # Execute Shipping's clear, header allocation, CRC and placement constructor.
    cpu.mem_map(state, 0x3FE000)
    cpu.mem_write(state, b"\xA5" * 0x3FE000)
    cpu.reg_write(x86.UC_X86_REG_EAX, state)
    run(0x123B59, 0x123B6A, limit=0x100000)
    if any(cpu.mem_read(state, 0x3FE000)):
        raise ValueError("Shipping left bytes in the game state buffer")
    run(0x123B6F, 0x123BE6, limit=50000)
    if (words(0x4E6080, 4) != (state, 0x128C, 0, 0x6520A449) or words(0x4E6094, 1)[0] != state
            or words(0x510C2C, 1)[0] != state + 0x1288 or words(state + 0x1288, 1)[0] != 0x453498):
        raise ValueError("Shipping game state header, allocation or checksum differs")
    run(0x123B30, 0x123BE8)
    run(0x123B00, 0x123B10, state, 0x3BE000, 4)
    run(0x123B15, 0x123B26, state + 0x3BE000, 0x40000, 0x404)

    # Follow the shell through global setup and stop before CreateDevice.
    for rate, progressive, x, y in ((0, 0, 48, 36), (50, 0, 48, 36), (60, 1, 32, 24)):
        cpu.mem_write(0x485AC0, struct.pack("<h", rate))
        cpu.mem_write(0x485AC5, bytes([progressive, progressive]))
        run(0x1205E, 0x129CD)
        screen = struct.unpack("<8h", cpu.mem_read(0x485A8A, 16))
        if screen != (0, 0, 480, 640, y, x, 480 - y, 640 - x):
            raise ValueError(f"Unexpected Shipping screen and frame bounds {screen}")
        if words(0x485AA0, 2) != (1, 0) or struct.unpack("<ff", cpu.mem_read(0x485AD4, 8)) != (0.015625, 1024.0):
            raise ValueError("Shipping frame index or clip planes differ")
        parameters = struct.unpack("<BBhiB", cpu.mem_read(0x485AC8, 9))
        present = words(words(cpu.reg_read(x86.UC_X86_REG_ESP), 1)[0], 13)
        if parameters != (0, 0, 1, 3, 1) or present[:2] != (640, 480) or present[11:] != (rate or 60, 1):
            raise ValueError(f"Unexpected Shipping device settings {parameters}, {present}")

    # The shell branches on the device even with the full rasterizer flag clear.
    cpu.reg_write(x86.UC_X86_REG_EBX, 0)
    run(0x12063, 0x12079)
    cpu.mem_write(0x5093B0, struct.pack("<I", stack))
    run(0x12063, 0x1206B)
    run(0x14264, 0x14278)
    if words(0x5093B0, 1)[0]:
        raise ValueError("Shipping retained the rasterizer device after release")
    print("Verified Shipping rasterizer bounds, presentation parameters, readiness and device clearing")

    # Stop before XInitDevices, then resume after it with dirty input globals.
    run(0x1206B, 0x1248E4, 3)
    devices = words(cpu.reg_read(x86.UC_X86_REG_ESP) + 4, 1)[0]
    if words(devices, 6)[1::2] != (4, 4, 4):
        raise ValueError("Unexpected Shipping input device counts")
    cpu.mem_write(0x4E61B8, b"\xA5" * 0x1B0)
    run(0x1248E9, 0x12495A)
    if words(0x4E61B8, 108) != (1, 0, 1) + (0,) * 105:
        raise ValueError("Shipping input startup flags or clear differ")
    cpu.reg_write(x86.UC_X86_REG_EAX, 101)
    run(0x12495F, 0x124987)
    elapsed = cpu.reg_read(x86.UC_X86_REG_ESI)
    if elapsed != 100:
        raise ValueError("Shipping did not clamp the first input interval")

    # Supply the same four samples as entry_input.cpp after XInputGetState.
    for index, x in enumerate((0, 1378, 2757, 4136)):
        pad = 0x4E61DC + 72 * index
        cpu.reg_write(x86.UC_X86_REG_EDI, pad + 32)
        cpu.mem_write(stack + 0x14, struct.pack("<I", pad + 32))
        cpu.mem_write(stack + 0x24, struct.pack("<H8B4h", 16, 255, 0, 0, 0, 0, 0, 0, 255,
                                               9000 + index * 1000, 32767, 0, 0))
        cpu.mem_write(stack + 0x3C, struct.pack("<I", elapsed))
        run(0x124C41, 0x124EAD, limit=1200)
        expected = bytearray(72)
        expected[0] = expected[7] = 255
        expected[16 + 12] = 1
        struct.pack_into("<H", expected, 32 + 12 * 2, elapsed)
        struct.pack_into("<hh", expected, 64, x, 32767)
        if cpu.mem_read(pad, 72) != expected:
            raise ValueError(f"Shipping first gamepad sample differs in slot {index}")

    # Check each handle passed to XInputClose and resume after that call.
    cpu.mem_write(0x4E61CC, struct.pack("<4I", 1, 2, 3, 4))
    run(0x120A9, 0x124937, 1)
    for handle in (2, 3, 4):
        run(0x12493C, 0x124937, handle)
    run(0x12493C, 0x124948)
    if any(words(0x4E61CC, 4)):
        raise ValueError("Shipping retained a gamepad handle")
    print("Verified Shipping input globals, first four gamepad samples and close order")

    # Use the same 32-byte runtime prefix as the native entry check.
    runtime = 0x2000000
    cpu.mem_map(runtime, 0x23000)
    manager = runtime + 32
    cpu.mem_write(0x510800, struct.pack("<3I", runtime, 32, 0))
    cpu.mem_write(manager, b"\xA5" * 0x20C)
    run(0x12070, 0x125438, limit=2000)
    if words(0x4E6380, 1)[0] != manager or cpu.mem_read(manager + 0x78, 2) != b"\0\1":
        raise ValueError("Shipping sound manager startup differs")

    # Skip heap allocation and supply an empty LRU for the physical request.
    run(0x2185DA, 0x2185E1, 0x208C)
    run(0x21860F, 0x21861C, 0x30FC)
    cpu.reg_write(x86.UC_X86_REG_ESI, stack + 0x100)
    high -= 0x300000
    run(0x218644, 0x21868E, high | 0x80000000, 0x300000, 4)
    stage(1, low, high)
    run(0x218693, 0x21869B)
    # A failed lruv_block_new returns directly without Profile's diagnostic calls.
    cpu.reg_write(x86.UC_X86_REG_EAX, 0xFFFFFFFF)
    run(0x218A28, 0x218AB5, limit=4)

    # Run the data array allocations with fixed time, rand and tick results.
    run(0x12543D, 0x219BBA, limit=50000)
    cpu.reg_write(x86.UC_X86_REG_EDI, 1)
    cpu.reg_write(x86.UC_X86_REG_ESI, 2)
    cpu.reg_write(x86.UC_X86_REG_EAX, 4)
    run(0x219BD0, 0x219C15)
    controller = words(0x51EBDC, 1)[0]
    if words(controller, 7) != (0x80800000, 0xFFFFFFFF, 7, 0, 0, 0, 0):
        raise ValueError("Shipping default playback controller differs")
    cpu.reg_write(x86.UC_X86_REG_EBX, 0)
    cpu.reg_write(x86.UC_X86_REG_EAX, 1)
    run(0x125507, 0x125540, 0x44A0C8, limit=50000)
    preferences = struct.unpack("<7h", cpu.mem_read(0x44A0C8, 14))
    if words(0x510804, 1)[0] != 0x1B7DC or preferences != (40, 41, 1, 36, 36, 1, 51):
        raise ValueError("Shipping sound allocations or preferences differ")
    channels, sources = words(0x4E6378, 2)
    if words(sources + 32, 2) != (384, 0xBC) or words(manager + 0x1B0, 3) != (0xFFFFFFFF, 0, 0x40C90FDB):
        raise ValueError("Shipping sound sources or initial reverb differ")
    # Resume after platform_sound_initialize with each possible return value.
    for success in (0, 1):
        cpu.reg_write(x86.UC_X86_REG_EAX, success)
        run(0x125545, 0x1255F4, limit=4000)
        expected = bytearray(0x1200)
        if success:
            for index in range(73):
                struct.pack_into("<iiB3xhh", expected, index * 36, -1, -1, index // 36, -1, -1)
        if cpu.mem_read(channels, len(expected)) != expected or cpu.mem_read(manager + 0x78, 1)[0] != success:
            raise ValueError("Shipping sound channel setup differs")
        if struct.unpack("<hh", cpu.mem_read(manager + 0x208, 4)) != (73 * success, 51 * success):
            raise ValueError("Shipping sound counts differ")
        if not success:
            cpu.mem_write(0x4E6374, bytes(4))
    run(0x12070, 0x1255F4)

    # Push map and level bounds, allocate 4,097 bytes of tags from the
    # low end, unload the level and switch map configurations.
    run(0x18EF41, 0x18EF70)
    stage(2, low, high)
    run(0x18EC2E, 0x18EC5D)
    stage(3, low, high)
    cpu.mem_write(0x54771C, struct.pack("<I", 4097))
    run(0x122941, 0x12298A, 0x80061000, 8192, 4)
    stage(3, low + 8192, high)
    run(0x18ED92, 0x18EDA3)
    stage(2, low, high)
    run(0x18EF34, 0x18EF70)
    stage(2, low, high)
    # Stop at the file close and resume at the clear in shell_dispose.
    run(0x12080, 0x12091)
    run(0x12096, 0x120A4, limit=0x960)
    if any(cpu.mem_read(0x4E3B60, 0x2540)):
        raise ValueError("Shipping retained game state globals after disposal")
    run(0x120A4, 0x12568C)
    if words(0x4E6374, 4) != (1, channels, sources, manager):
        raise ValueError("Shipping released a shared sound manager")
    run(0x120A4, 0x12560C)
    # Skip the cache allocator and DirectSound releases.
    run(0x125616, 0x12568C)
    if any(words(0x4E6374, 4)) or cpu.mem_read(sources + 0x29, 1)[0]:
        raise ValueError("Shipping sound disposal differs")
    print("Verified Shipping sound cache, preferences, channel setup, reference count and release")
    # Sound, input, video, animation and both font caches precede the header clear.
    calls(0x120A4, (0x125600, 0x124920, 0x141C0, 0x123310, 0x141190, 0x140AA0))
    cpu.mem_write(0x4E2920, b"\xA5" * 0x1220)
    run(0x120C2, 0x120D0, limit=0x490)
    if any(cpu.mem_read(0x4E2920, 0x1220)):
        raise ValueError("Shipping retained font headers on shutdown")
    # Supply four distinct worker handles and stop before each close.
    cpu.mem_write(0x4E0354, struct.pack("<4I", 1, 2, 3, 4))
    for start, resume, handle in ((0x120D0, 0x120DB, 1), (0x120DB, 0x120E7, 4),
                                  (0x120E7, 0x120F3, 3), (0x120F3, 0x120FE, 2)):
        run(start, 0x2D1F3A, resume, handle)
    run(0x120FE, 0x3312FA, 0x12115, runtime, 0, 0x8000)
    # Startup leaves the lock clear. Set it so a missed reset is visible.
    cpu.mem_write(0x5107FC, b"\x01")
    run(0x12115, 0x1212F)
    if any(words(0x5107FC, 4)):
        raise ValueError("Shipping retained runtime state after release")
    print("Verified Shipping shell branches, service order, handle closes and runtime release")
    run(0x121DC, 0x121F0, 0x80061000)
    if any(words(0x4E6420, 13)):
        raise ValueError("Shipping retained physical memory bounds at shutdown")
    print("Verified Shipping allocation arguments, game state, tag rounding, stage bounds and release")

    # Skip the directory check and supply the cached English language, then
    # give the menu allocator writable storage after the virtual call.
    menu = 0x3000000
    cpu.mem_map(menu, 0x6C000)
    cpu.mem_write(0x47FF38, bytes(4))
    run(0x21569B, 0x215718, limit=256)
    run(0x215883, 0x215888, 0x6BF00)
    cpu.reg_write(x86.UC_X86_REG_EAX, menu)
    run(0x21588A, 0x2158F2, limit=100000)
    if words(menu + 0x4BEFC, 1) != (123,) or words(0x55C15C, 1) != (124,):
        raise ValueError("Shipping menu index salt differs")
    run(0x216760, 0x2167FF, limit=4096)
    # Exercise the actual controller 1 setter, getter and built-in profile read.
    name, index, profile = stack + 16, stack + 48, stack + 64
    cpu.mem_write(name, "dEfAuLt\0".encode("utf-16le"))
    cpu.mem_write(stack + 4, struct.pack("<I", name))
    cpu.reg_write(x86.UC_X86_REG_EAX, 1)
    run(0x120DF0, 0x120E19, limit=512)
    cpu.reg_write(x86.UC_X86_REG_EAX, 1)
    cpu.reg_write(x86.UC_X86_REG_ECX, index)
    run(0x120E20, 0x120E33, limit=4096)
    slot, = words(index, 1)
    if slot != (123 << 22 | 1 << 21):
        raise ValueError("Shipping remembered profile lookup differs")
    for selected, stop, display in ((slot, 0x1A055A, "Default"), (0xFFFFFFFF, 0x1A0552, "Guest")):
        cpu.mem_write(profile, b"\xA5" * 0x1E0)
        cpu.reg_write(x86.UC_X86_REG_EDX, selected)
        cpu.reg_write(x86.UC_X86_REG_EAX, profile)
        run(0x1A0540, stop, limit=4096)
        expected = bytearray(0x1E0)
        expected[4] = 1
        expected[8:8 + len(display) * 2] = display.encode("utf-16le")
        expected[0x102] = 3
        expected[0x118] = expected[0x11B] = 10
        if not cpu.reg_read(x86.UC_X86_REG_AL) or cpu.mem_read(profile, len(expected)) != expected:
            raise ValueError(f"Shipping {display} profile differs")
    # Compare UTF-16 code units with Shipping's C-locale _wcsicmp.
    cpu.ctl_flush_tb()
    for left, right, difference in (("\u9810\u8a2dZ", "\u9810\u8a2dz", 0), ("\u00c9", "\u00e9", -32)):
        cpu.mem_write(name, (left + "\0").encode("utf-16le"))
        cpu.mem_write(profile, (right + "\0").encode("utf-16le"))
        cpu.mem_write(stack + 4, struct.pack("<II", name, profile))
        run(0x320E4C, 0x320ED3)
        if cpu.reg_read(x86.UC_X86_REG_EAX) != difference & 0xFFFFFFFF:
            raise ValueError("Shipping profile name comparison differs")
    print("Verified Shipping menu storage, remembered controller name, Default and Guest profiles")

    # Supply only the directory and dashboard name returned by the device.
    # Run the retail prefix parser, cached lookup and queue submission up to
    # the first request for a free worker slot.
    unit_map = menu + 0xBEF8
    entry = unit_map + 4
    dashboard, completion = stack + 0x300, stack + 0x400
    directory = b"u:\\000000000001\\"
    cpu.mem_write(unit_map, struct.pack("<I", 1) + directory.ljust(64, b"\0"))
    for label, language, display in (("Unknown: Other", 255, "Unknown: Other"),
                                     ("Perfil: Sierra\U0001f680", 4, "Sierra\U0001f680"),
                                     ("Profile: \u9810\u8a2d", 0, "\u9810\u8a2d")):
        cpu.mem_write(dashboard, (label + "\0").encode("utf-16le"))
        cpu.mem_write(stack + 4, struct.pack("<4I", dashboard, 0, entry + 61, entry + 20))
        run(0x216E50, 0x216F41 if language == 255 else 0x216F78, limit=16384)
        expected = (display + "\0").encode("utf-16le")
        if cpu.mem_read(entry + 61, 1)[0] != language or cpu.mem_read(entry + 20, len(expected)) != expected:
            raise ValueError(f"Shipping dashboard lookup differs for {label}")
        cpu.mem_write(stack + 4, struct.pack("<I", completion))
        cpu.reg_write(x86.UC_X86_REG_EDX, 123 << 22)
        cpu.reg_write(x86.UC_X86_REG_EBX, profile)
        cpu.reg_write(x86.UC_X86_REG_EAX, 480)
        if language == 255:
            run(0x2162B0, 0x2163CC)
            if cpu.reg_read(x86.UC_X86_REG_AL):
                raise ValueError("Shipping accepted an unknown dashboard prefix")
            continue
        cpu.mem_write(completion, b"\xA5" * 0x10C)
        run(0x2162B0, 0x1A182C, limit=4096)
        task = cpu.reg_read(x86.UC_X86_REG_ESP) + 8  # saved EDI and ESI
        if (words(task, 3) != (0x2ACCD0, profile, 480) or cpu.mem_read(task + 12, 1)[0] or
                words(task + 16, 1) != (completion,) or cpu.mem_read(task + 39, 1)[0] != 16 or
                cpu.mem_read(completion, 3) != bytes(3) or words(completion + 0x108, 1) != (0xBF800000,) or
                cpu.mem_read(completion + 8, len(directory) + 8) != directory + b"profile\0"):
            raise ValueError("Shipping queued profile read differs")
    print("Verified Shipping dashboard prefixes, U: path and queued profile read context")

    # With a directory assigned, run the original new-profile defaults
    # through the call to the blocking writer. Supply only the seed and slot.
    seed = stack + 0x600
    cpu.mem_write(0x4E7408, struct.pack("<I", seed))
    cpu.mem_write(seed + 4, struct.pack("<I", 12345))
    display = "Orion\U0001f680"
    encoded = (display + "\0").encode("utf-16le")
    cpu.mem_write(name, encoded)
    cpu.mem_write(stack + 4, struct.pack("<II", 0, name))
    run(0x1A03A0, 0x215C00, 0x1A03B8, 0, name)
    cpu.reg_write(x86.UC_X86_REG_EAX, 123 << 22)
    run(0x1A03B8, 0x216240, limit=4096, stack_pointer=cpu.reg_read(x86.UC_X86_REG_ESP) + 12)
    source = cpu.reg_read(x86.UC_X86_REG_EDX)
    expected = bytearray(480)
    expected[8:8 + len(encoded)] = encoded
    expected[0xEC:0xFC] = b"\xff" * 16
    expected[0x102] = 3
    expected[0x118:0x11C] = bytes([9, 12, 12, 9])
    expected[0x11D:0x11F] = bytes([55, 10])
    if words(seed + 4, 1) != (483019191,) or cpu.mem_read(source, 480) != expected:
        raise ValueError("Shipping new profile or local seed differs")

    cpu.mem_write(profile, bytes(expected))
    cpu.mem_write(entry + 20, encoded)
    cpu.mem_write(completion, b"\xA5" * 0x10C)
    cpu.reg_write(x86.UC_X86_REG_EDX, 123 << 22)
    cpu.reg_write(x86.UC_X86_REG_EAX, profile)
    cpu.reg_write(x86.UC_X86_REG_ECX, completion)
    run(0x1A0680, 0x1A182C, limit=4096)
    task = cpu.reg_read(x86.UC_X86_REG_ESP) + 8
    if (words(task, 3) != (0x2ACDE0, profile, 480) or cpu.mem_read(task + 12, 1)[0] or
            words(task + 16, 1) != (completion,) or cpu.mem_read(task + 39, 1)[0] != 16 or
            cpu.mem_read(completion, 3) != bytes(3) or words(completion + 0x108, 1) != (0xBF800000,) or
            words(completion + 8, 1) != (123 << 22,) or cpu.mem_read(completion + 12, 64) != cpu.mem_read(entry, 64)):
        raise ValueError("Shipping queued profile write differs")
    print("Verified Shipping profile defaults, appearance, local seed and queued profile write context")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    check(parser.parse_args().image)
