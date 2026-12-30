"""Compare TU player profile records, completion order and failure handling."""

import argparse
import struct
import subprocess
from pathlib import Path


NAME = "Test \u03A9"


def new_profile(sensitivity):
    # The six colour and emblem draws start at seed 42.
    profile = bytearray(480)
    profile[8:20] = NAME.encode("utf-16le")
    profile[0xEC:0xFC] = b"\xff" * 16
    profile[0x102] = sensitivity
    profile[0x118:0x11F] = bytes([9, 15, 8, 9, 0, 43, 17])
    return profile


def expected():
    profile = bytearray(480)
    profile[4] = 1
    profile[0x102] = 3
    profile[0x118] = profile[0x11B] = 10
    yield "1 0", bytes(profile)
    profile[8:18] = "Guest".encode("utf-16le")
    yield "1 0", bytes(profile)

    # A new profile is no longer a guest. All four difficulty slots start at NONE.
    profile = new_profile(3)
    yield "create write wait 11 0", bytes(profile)
    yield "read wait 11 0", bytes(profile)
    profile[0x102] = 7
    yield "write wait 1 0", bytes(profile)
    profile[0x102] = 8
    yield "write 1 0", bytes(profile)
    yield "0 0", bytes(profile)
    yield "0 0", bytes(profile)
    yield "write 0 0", bytes(profile)
    yield "write wait 0 2", bytes(profile)
    yield "create write wait error delete -1 2", bytes(profile)

    # Even on failure the caller's existing record goes through fixup.
    existing = profile.copy()
    existing[0x102] = 9
    existing[0x118:0x128] = bytes(16)
    yield "read wait 0 3", bytes(existing)
    yield "read wait 1 3", bytes(profile)


def native(exe):
    output = subprocess.check_output([exe], text=True, timeout=15)
    for line in output.splitlines():
        calls, record = line.rsplit(" ", 1)
        yield calls, bytes.fromhex(record)


def original():
    from tu_replay import STACK, TUReplay, require, x86

    tu = TUReplay()
    cpu = tu.cpu
    profile, name, seed = STACK + 0x5000, STACK + 0x5600, STACK + 0x5800
    completion, index = STACK + 0x6000, STACK + 0x6200
    encoded = NAME.encode("utf-16le") + bytes(2)
    cpu.mem_write(name, encoded)
    cpu.mem_write(name + 64, "test \u03A9".encode("utf-16le") + bytes(2))
    tu.write(seed, 42)
    events = []
    stored = bytes(480)
    pending = None
    accept = success = True
    new_slot = 11

    def enumerate_profiles(controller, kind, count, indices, defaults, *_):
        require((controller, kind, defaults) == (255, 0, 1), "unexpected enumeration")
        cpu.mem_write(count, struct.pack("<H", 1))
        tu.write(indices, 11)

    def display(slot, buffer, *_):
        require(slot == 11, "unexpected display slot")
        cpu.mem_write(buffer, encoded)
        return buffer

    def queue(slot, buffer, size, done, writing):
        nonlocal pending
        require(slot == (new_slot if writing else 11) and size == 480 and not pending and done and buffer,
                "unexpected profile I/O")
        events.append("write" if writing else "read")
        if accept:
            pending = buffer, done, writing
            cpu.mem_write(done, b"\0")
        return accept

    def write(slot, display_name, buffer, size, done, *_):
        require(display_name == buffer + 8, "unexpected name field")
        return queue(slot, buffer, size, done, True)

    def finish(done):
        nonlocal pending, stored
        buffer, requested, writing = pending
        require(done == requested and not cpu.mem_read(done, 1)[0], "wrong completion")
        if not writing:
            cpu.mem_write(buffer, stored)
        elif success:
            stored = bytes(cpu.mem_read(buffer, 480))
        error = 2 if writing else 3
        cpu.mem_write(done, struct.pack("<BBBxI", 1, 0, success, 0 if success else error))
        pending = None

    def wait(done, idle, *_):
        require(idle == 1, "expected sound idle")
        events.append("wait")
        finish(done)

    def create(kind, controller, display_name, *_):
        require((kind, controller, display_name) == (0, 0, name), "unexpected creation")
        events.append("create")
        return new_slot

    def delete(slot, *_):
        require(slot == 12, "wrong rollback slot")
        events.append("delete")

    def report(result, source=None):
        require(not pending, "outstanding profile I/O")
        error, = tu.words(0x141CDD4)  # g_saved_game_files_globals.last_error
        calls = " ".join([*events, str(result), str(error)])
        events.clear()
        return calls, bytes(cpu.mem_read(source, 480)) if source else stored

    def new_profile():
        tu.run("player_profile_new", 0, name)
        return struct.unpack("<i", struct.pack("<I", cpu.reg_read(x86.UC_X86_REG_EAX)))[0]

    tu.service("saved_game_files_enumerate_available_to_controller", enumerate_profiles)
    tu.service("saved_game_file_get_display_name", display)
    tu.service("create_enumerated_saved_game_file", create)
    tu.service("delete_enumerated_saved_game_file", delete)
    tu.service("get_local_random_seed_address", lambda *_: seed)
    tu.service("random_seed_debug", lambda *_: None)
    tu.service("error", lambda *_: events.append("error"))
    tu.service("saved_game_file_write_nonblocking", write)
    tu.service("saved_game_file_read_nonblocking", lambda *args: queue(*args[:4], False))
    tu.service("async_yield_until_done", wait)
    tu.run("player_profiles_initialize")
    tu.run("player_profile_initialize_default", profile)
    yield report(1, profile)
    yield report(tu.run("player_profile_get", 0xFFFFFFFF, profile), profile)
    yield report(new_profile())
    require(tu.words(seed) == (110225632,), "unexpected colour seed")
    require(tu.run("player_profile_get_by_name", name + 64, profile, index), "profile not found")
    slot, = tu.words(index)
    yield report(slot, profile)
    cpu.mem_write(profile + 0x102, b"\x07")
    yield report(tu.run("player_profile_save_blocking", slot, profile))
    cpu.mem_write(profile + 0x102, b"\x08")
    require(tu.run("player_profile_save_nonblocking", slot, profile, completion), "write refused")
    require(pending == (profile, completion, True), "wrong queued write")
    finish(completion)
    yield report(cpu.mem_read(completion + 2, 1)[0])
    yield report(tu.run("player_profile_save_blocking", 0xFFFFFFFF, profile))
    yield report(tu.run("player_profile_save_nonblocking", 0xFFFFFFFF, profile, completion))
    accept = False
    yield report(tu.run("player_profile_save_blocking", slot, profile))
    accept = True
    success = False
    cpu.mem_write(profile + 0x102, b"\x09")
    yield report(tu.run("player_profile_save_blocking", slot, profile))
    new_slot = 12
    yield report(new_profile())
    cpu.mem_write(profile + 70, b"X")
    cpu.mem_write(profile + 0x151, b"\xff")
    cpu.mem_write(profile + 0x118, b"\x7f")
    yield report(tu.run("player_profile_get", slot, profile), profile)
    success = True
    yield report(tu.run("player_profile_get", slot, profile), profile)
    tu.run("player_profiles_dispose")


def check_profile_read_failures():
    from tu_replay import STACK, TUReplay, require

    tu = TUReplay()
    cpu = tu.cpu
    name, data, completion, task = (STACK + offset for offset in (0x5000, 0x5200, 0x5400, 0x5600))
    cpu.mem_write(name, b"u:\\000000000000\\profile\0")
    calls = []

    def queue(callback, context, size, priority, done, *_):
        require(callback == tu.target("saved_game_read_async_callback") and size == 16 and done == completion,
                "unexpected TU profile task")
        cpu.mem_write(task, bytes(cpu.mem_read(context, size)))
        calls.append("queue")
        return 1

    def open_file(*_):
        calls.append("open")
        return int(opened)

    def read(file, size, silent, dest, *_):
        require(size == 480 and dest == data, "unexpected TU profile read")
        calls.append("read")
        cpu.mem_write(dest, b"part")
        return 0

    tu.service("async_queue_simple_callback", queue)
    tu.service("file_open", open_file)
    tu.service("file_read", read)
    tu.service("file_close", lambda *_: calls.append("close"))
    for opened in (False, True):
        calls.clear()
        cpu.mem_write(data, bytes(480))
        require(tu.run("saved_game_async_queue_read", name, data, 480, 0, completion), "queue rejected")
        result = tu.run("saved_game_read_async_callback", 0, task, 16)
        require(result == 1 and tu.words(completion, 2) == (0, 3 if opened else 4), "profile read error")
        require(calls == (["queue", "open", "read", "close"] if opened else ["queue", "open"]), "profile calls")
        require(cpu.mem_read(data, 480) == ((b"part" + bytes(476)) if opened else bytes(480)), "temporary buffer")
    print("TU verified profile open and short read failures")


def check(results):
    for n, ((calls, record), (observed, data)) in enumerate(zip(expected(), results, strict=True), 1):
        if calls != observed:
            raise ValueError(f"profile {n}: expected {calls}, got {observed}")
        if len(data) != len(record):
            raise ValueError(f"profile {n}: got {len(data)} bytes")
        if record != data:
            offset = next(i for i, pair in enumerate(zip(record, data)) if pair[0] != pair[1])
            raise ValueError(f"profile {n} byte {offset:#x}: expected {record[offset]}, got {data[offset]}")
    print(f"TU verified {n} profile results including all 480 bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", nargs="?", type=Path)
    args = parser.parse_args()
    check(native(args.exe) if args.exe else original())
    if not args.exe:
        check_profile_read_failures()
