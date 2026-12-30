"""Exercise the sep27 file, cache and positional read callers after building the host."""

import argparse
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from test_retail_inventory import SECTOR, fixture
from check_x86 import check_image, compiler, xbox_cpp_flags, sep27_section as section
from libraries import BUILD
from native_sources import ASYNC, MANIFEST, PORT, SOURCE, cache_startup, file_paths, functions, queue, unicode_strings


def callers():
    # Keep the original cache state machine and callbacks. Isolate the
    # console kernel, renderer and preference storage.
    files = "tag_files/files_windows.cpp"
    cache = "cache/cache_files.cpp"
    maps = "cache/cache_files_windows.cpp"
    return "\n".join([
        section("shell/shell.h", "#define BUILD_NUMBER", "\n"),
        section("cseries/debug_memory.h", "#define system_debug_memory_internal", "\n"),
        *functions("main/game_preferences.cpp", "global_preferences_get_last_language global_preferences_set_last_language "
                   "global_preferences_get_build_number global_preferences_set_build_number"),
        *functions("cache/cache_file_dynamic.cpp", "dynamic_cache_file_initialize dynamic_cache_file_dispose"),
        *functions("cseries/cseries.cpp", "csstricmp csstrnzcpy csstrnzcat csstrnlen csstrnlwr csstrtok csnzprintf"),
        *functions("tag_files/tag_files.cpp", "tag_name_strip_path"),
        *functions("tag_files/files.cpp", "file_reference_create file_reference_create_from_path "
                   "file_reference_add_directory file_reference_set_name file_reference_get_name file_reference_get_fullpath "
                   "file_is_readable file_read_into_buffer"),
        section("cseries/profile.cpp", "c_stop_watch::c_stop_watch()", "\n}"),
        *functions("cseries/profile.cpp", "c_stop_watch::start c_stop_watch::hold c_stop_watch::stop "
                   "c_stop_watch::get_current_delta c_stop_watch::total_elapsed_time_in_cycles"),
        *file_paths(),
        section(files, "struct s_windows_file_reference_info :", "\n};"),
        section(files, "static __int64 file_timers", "\n};"),
        *functions(files, "file_error file_open file_close file_get_position file_set_position file_get_eof "
                   "file_read file_read_from_position"),
        *cache_startup(),
        *functions(cache, "cache_file_offset_get_bits cache_file_offset_set_bits cache_file_offset_get_shared_type "
                   "cache_file_offset_set_shared_type cache_file_offset_make_not_shared cache_file_read compute_realtime_checksum"),
        *functions(maps, "cache_file_read_ex cache_file_block_until_not_busy cache_requests_flush cache_file_close "
                   "cache_file_open cached_map_files_find_map cached_map_files_find_free_map new_slot_is_better_fit "
                   "map_names_are_equal"),
        section(maps, "bool cache_files_copy_map_start_only(", "\n\treturn halting;\n}"),
        "#undef THIS_FILE",
        section("main/loading.cpp", "struct s_main_loading_action\n{", "\n};"),
        section("main/loading.cpp", "static bool main_loading_get_action(s_main_loading_action *out_action)\n{", "\n}"),
        *functions("main/loading.cpp", "main_loading_idle main_loading_is_idle"),
    ])


def copy_fixture():
    data = fixture()
    # Three solo scenarios, each spanning three 256 KiB transfers. Keep
    # different data at the same offsets to expose stale slot reads.
    size = 0x80000 + 2 * SECTOR
    for i in range(3):
        offset = (36 + 2 * i) * SECTOR
        struct.pack_into("<3B", data, offset + 0x174, i >= 1, i >= 2, 0)
        struct.pack_into("<2Q", data, offset + 0x180, 1, 2)
        struct.pack_into("<4s", data, offset + 0x2D0, b"sgat")
    start = 42 * SECTOR
    header = data[start:start + 2 * SECTOR]
    del data[start:]
    for index, name in enumerate((b"test.map", b"second.map", b"damaged.map", b"arena.map")):
        right = (4 + index) * 16 if index < 3 else 0
        struct.pack_into("<HHIIBB48s", data, 34 * SECTOR + (3 + index) * 64,
                         0, right, len(data) // SECTOR, size, 0, len(name), name)
        cache = header + bytes([0xAD + index]) * (size - len(header))
        struct.pack_into("<I", cache, 8, size)
        struct.pack_into("<I", cache, 2 * SECTOR, 101 + index)
        # The repeated fill cancels in pairs. The tags signature and
        # the one differing word remain in the realtime checksum.
        checksum = int.from_bytes(b"sgat", "little") ^ (101 + index) ^ (0xADADADAD + index * 0x01010101)
        struct.pack_into("<I", cache, 0x2D0, checksum)
        struct.pack_into("<I", cache, 0x144, 1000 + index)
        if index == 3:
            struct.pack_into("<h", cache, 0x140, 1)
        if index == 2:
            cache[-1] ^= 1
        data.extend(cache)
    return data


def check_recovery(exe, image, root):
    """Restart the real callers after changing only generated cache files."""
    root = Path(root)
    command = [exe, image, root, "fixture"]
    files = [root / f"{'z' if i < 2 else 'n'}-cache{i:03d}.map" for i in range(6)]
    sentinel = root / "profile.dat"
    sentinel.write_bytes(b"preserve")
    obsolete = [root / "z-cache006.map", root / "n-cache019.map"]
    for path in obsolete:
        path.touch()
    subprocess.run([*command, "copy"], check=True, timeout=45)
    if any(path.exists() for path in obsolete):
        raise ValueError("Obsolete utility slots survived startup")

    def inspect(expected, mode="inspect"):
        result = subprocess.run([*command, mode], check=True, timeout=45, stdout=subprocess.PIPE, text=True)
        if f"Recovered slots {expected}" not in result.stdout.splitlines():
            raise ValueError(f"{mode} expected slots {expected}, got {result.stdout}")

    def header(path):
        with path.open("rb") as stream:
            return stream.read(SECTOR)

    headers = [header(path) for path in files]
    inspect("111111")
    if headers != [header(path) for path in files]:
        raise ValueError("Warm discovery rewrote a slot header")

    def check_change(slot, offset, value, expected):
        with files[slot].open("r+b") as stream:
            stream.seek(offset)
            stream.write(value)
        inspect(expected)
        with files[slot].open("r+b") as stream:
            stream.write(headers[slot])

    # Shipping consults the DVD only for the campaign shared slot.
    for i, data in enumerate(headers):
        check_change(i, 0x144, bytes([data[0x144] ^ 1]), "101111" if i == 1 else "111111")
    for slot, offset, value, expected in (
        (5, 0x188, bytes(8), "111111"),       # shared dates apply at copy time
        (5, 0x190, bytes(8), "111111"),       # unused dependency
        (0, 0, bytes(4), "011111"),           # unavailable multiplayer shared
        (1, 0x20, b"d:\\maps\\missing.map\0", "101111"),
        (3, 0x20, b"d:\\maps\\missing.map\0", "111111"),
        (3, 0x20, b"x" * 256, "111011"),      # unterminated cache path
        (4, 0x198, b"x" * 32, "111101"),      # unterminated name
        (5, 0x174, b"\x02", "111110"),        # invalid bool representation
    ):
        check_change(slot, offset, value, expected)

    # A stale shared file still prevents a new copy before the first body read.
    with files[0].open("r+b") as stream:
        stream.seek(0x178)
        stream.write(bytes(8))
    subprocess.run([*command, "dependency"], check=True, timeout=45, stdout=subprocess.PIPE)
    with files[0].open("r+b") as stream:
        stream.write(headers[0])

    subprocess.run([*command, "interrupt"], check=True, timeout=45, stdout=subprocess.PIPE)
    cleared = [i for i in (4, 5) if header(files[i]) == bytes(SECTOR)]
    if len(cleared) != 1:
        raise ValueError("An interrupted transfer must clear just its destination")
    inspect("111101" if cleared[0] == 4 else "111110")
    subprocess.run([*command, "refill"], check=True, timeout=45, stdout=subprocess.PIPE)
    inspect("111111")
    subprocess.run([*command, "recover"], check=True, timeout=45)

    # The first size mismatch invalidates every later slot on both drives.
    with files[1].open("r+b") as stream:
        stream.truncate(1)
    inspect("100000")
    inspect("000000", "language")
    with files[0].open("r+b") as stream:
        stream.write(headers[0])
    inspect("100000")
    inspect("000000", "build")
    files[5].unlink()
    files[5].hardlink_to(sentinel)
    inspect("000000", "linked")
    if sys.platform == "linux":
        files[5].unlink()
        files[5].symlink_to(sentinel)
        inspect("000000", "linked")
    if sentinel.read_bytes() != b"preserve":
        raise ValueError("Unrelated file changed during cache cleanup")
    print("Verified utility drive recovery, interrupted copy, damaged slots, language and build changes")


def check(directory, image):
    windows = sys.platform == "win32"
    output = BUILD / ("windows" if windows else "linux")
    library = output / "sdl" / ("Release/SDL3.lib" if windows else "libSDL3.so.0")
    runtime = output / ("SDL3.dll" if windows else library.name)
    shutil.copyfile(runtime, directory / runtime.name)
    (directory / "file_callers.inc").write_text(callers(), encoding="utf-8")
    (directory / "async_queue.inc").write_text(queue(), encoding="utf-8")
    (directory / "unicode.inc").write_text(unicode_strings(), encoding="utf-8")
    exe = directory / ("file_reads.exe" if windows else "file_reads")
    flags = ["-D_CRT_SECURE_NO_WARNINGS"] if windows else ["-Wl,-rpath,$ORIGIN"]
    # sep27 writes a default-constructed header after resizing a slot.
    # Keep uninitialised stack bytes out of persistent files.
    subprocess.run([*compiler(), "-ftrivial-auto-var-init=zero", "-std=c++17", "-O2", "-msse2", "-fms-extensions", "-fasm-blocks",
                    "-DOPENH2_TEST_ASYNC", "-DOPENH2_NATIVE", "-DOPENH2_VERIFY_SEP27", "-D_XBOX",
                    "-fshort-wchar", *xbox_cpp_flags(),
                    "-fuse-ld=lld", *flags, "-I", directory, "-I", BUILD / "source/SDL/include", "-I", "src", "-I", "include",
                    "-I", SOURCE, *MANIFEST["files"], ASYNC, SOURCE / "cseries/async_task_buffer.cpp",
                    "src/files/file_references.cpp", "src/files/player_storage.cpp", "src/text/unicode.cpp",
                    "tests/file_reads.cpp", library, "-o", exe],
                   cwd=PORT, check=True)
    check_image(exe, sys.platform)
    data = copy_fixture()
    path = directory / "fixture.iso"
    path.write_bytes(data)
    with tempfile.TemporaryDirectory(dir=directory) as root:
        check_recovery(exe, path, root)
    if path.read_bytes() != data:
        raise ValueError("The read-only fixture changed")
    if image:
        with tempfile.TemporaryDirectory(dir=directory) as root:
            subprocess.run([exe, image.resolve(), root, "retail", "copy"], cwd=root, check=True, timeout=120)
            subprocess.run([exe, image.resolve(), root, "retail", "recover"], cwd=root, check=True, timeout=120)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        check(Path(temp), args.image)
