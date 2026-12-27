"""Exercise TU Debug cache reads on a generated disc and, locally, a retail ISO."""

import hashlib
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from test_retail_inventory import SECTOR, fixture
from retail_inventory import disc_files, hash_extent, read_at


PAYLOAD = (bytes(range(251)) * 1088)[:0x42000]


def replay():
    """Check the original TU queue submission and callback with simulated kernel reads."""
    from tu_replay import STACK, TUReplay, require

    tu = TUReplay()
    task, count, done, buffer = STACK + 0x1000, STACK + 0x1100, STACK + 0x1104, STACK + 0x2000
    data = PAYLOAD
    pages, errors, reads = [], [], []
    position = 0

    def submit(priority, source, category, callback, flag, *_):
        require(callback == tu.target("async_read_position_callback") and flag == done, "wrong task")
        tu.cpu.mem_write(task, bytes(tu.cpu.mem_read(source, 40)))
        return 1

    def seek(file, offset, high, method, *_):
        nonlocal position
        if not file:
            return 0xFFFFFFFF
        if method == 0:
            position = offset
        return position

    def read(file, address, size, result, *_):
        nonlocal position
        chunk = data[position:position + size]
        reads.append((position, size))
        position += len(chunk)
        tu.cpu.mem_write(address, chunk)
        tu.write(result, len(chunk))
        return 1

    tu.service("async_task_add", submit)
    tu.service("_XQueryMemoryProtect@4", lambda address, *_: pages.append(address) or 4)
    tu.service("_SetFilePointer@16", seek)
    tu.service("_ReadFile@20", read)
    tu.service("_GetLastError@0", lambda *_: 6)
    tu.service("error", lambda priority, message, code, *_: errors.append((priority, code)))
    tu.service("system_milliseconds", lambda *_: 0)

    for handle, offset, size, expected, transfers in (
            (1, 512, 0x40200, 0x40200, [(512, 0x40000), (0x40200, 512)]),
            (1, len(data) - 512, 1024, 512, [(len(data) - 512, 1024)]),
            (0, 0, 512, 0xFFFFFFFF, [])):
        pages.clear()
        reads.clear()
        tu.write(count, 0xFFFFFFFF)
        tu.cpu.mem_write(buffer, b"\xCC" * size)
        require(tu.run("async_read_position", handle, buffer, size, offset, 0, 0, count, done) == 1, "task rejected")
        require(pages == list(range(buffer, buffer + size, 4096)), "wrong page checks")
        if len(transfers) == 2:
            require(tu.run("async_read_position_callback", task) == 0 and tu.words(count)[0] == 0x40000,
                    "expected a retry after 256 KiB")
        require(tu.run("async_read_position_callback", task) == 1, "expected completion")
        require(reads == transfers and tu.words(count)[0] == expected, "wrong transfer or count")
        chunk = data[offset:offset + size] if handle else b""
        require(tu.cpu.mem_read(buffer, size) == chunk.ljust(size, b"\xCC"), "wrong transfer contents")
        require(errors == ([] if handle else [(2, 6)]), "wrong TU error")
    print("Verified TU executable page checks, retry, short read and failed seek")


def check(exe, image, expected):
    with image.open("rb") as stream:
        files = disc_files(stream, stream.seek(0, 2))[1]
        scenarios = ["D:\\" + name.replace("/", "\\") for name, (offset, _) in files.items()
                     if name.endswith(".map") and int.from_bytes(read_at(stream, offset + 0x140, 2), "little") < 2]
    if len(scenarios) != expected:
        raise ValueError(f"Expected {expected} campaign and multiplayer maps, found {len(scenarios)}")
    subprocess.run([exe, image, *scenarios], check=True, timeout=30)


def main(exe):
    with tempfile.TemporaryDirectory() as temp:
        image = Path(temp) / "fixture.iso"
        data = fixture()
        # Extend the last directory entry beyond the TU callback's 256 KiB limit.
        data.extend(PAYLOAD)
        size = len(data) - 42 * SECTOR
        struct.pack_into("<I", data, 34 * SECTOR + 3 * 64 + 8, size)
        struct.pack_into("<I", data, 42 * SECTOR + 8, size)
        image.write_bytes(data)
        check(exe, image, 1)

    if "OPENH2_TEST_ISO" in os.environ:
        from check_tu_startup import DISC_SHA256
        image = Path(os.environ["OPENH2_TEST_ISO"])
        with image.open("rb") as stream:
            if hash_extent(stream, 0, stream.seek(0, 2), hashlib.sha256())[0] != DISC_SHA256:
                raise ValueError("Expected the reference retail ISO")
        replay()
        check(exe, image, 27)


if __name__ == "__main__":
    main(sys.argv[1])
