"""Exercise the sep27 file, cache and positional read callers after building the host."""

import argparse
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from test_retail_inventory import SECTOR, fixture
from check_x86 import check_image, compiler, sep27_cpp_flags, sep27_section as section
from libraries import BUILD


PORT = Path(__file__).resolve().parents[1]
SOURCE = PORT.parent / "versions/02.09.27.09809/source"


def functions(path, names):
    """Select complete, unmodified definitions with sep27's column-zero braces."""
    text = (SOURCE / path).read_text(encoding="utf-8")
    for name in names.split():
        pattern = rf"^[\w *:]*\b{re.escape(name)}\([^\n]*\)(?: const)?\n\{{\n.*?^\}}"
        matches = re.findall(pattern, text, re.M | re.S)
        if len(matches) != 1:
            raise ValueError(f"Expected one definition of {name} in {path}")
        yield matches[0]


def queue():
    source = "cseries/async.cpp"
    return "\n".join([
        section(source, "enum\n{\n\tk_async_queue_element_count", "unsigned __int64 cycle_count;\n};"),
        section(source, "static s_async_statistics volatile g_async_statistics",
                "async_task_times task_timings[k_async_task_timing_count] = {};"),
        *functions(source, "work_list_lock_internal work_list_unlock free_list_lock_internal free_list_unlock "
                   "free_list_get_and_remove free_list_add work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume "
                   "work_list_add work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend "
                   "work_list_remove async_task_add async_category_in_queue async_tasks_in_queue "
                   "async_task_change_priority async_record_seek async_record_read async_record_write"),
    ])


def callers():
    # Keep the original cache state machine and callbacks. Isolate the
    # console kernel, renderer and preference storage.
    files = "tag_files/files_windows.cpp"
    cache = "cache/cache_files.cpp"
    maps = "cache/cache_files_windows.cpp"
    helpers = "cseries/async_helpers.cpp"
    return "\n".join([
        section("shell/shell.h", "#define BUILD_NUMBER", "\n"),
        section("cseries/debug_memory.h", "#define system_debug_memory_internal", "\n"),
        *functions("main/game_preferences.cpp", "global_preferences_get_last_language global_preferences_set_last_language "
                   "global_preferences_get_build_number global_preferences_set_build_number"),
        *functions("cache/cache_file_dynamic.cpp", "dynamic_cache_file_initialize dynamic_cache_file_dispose"),
        *functions("cseries/cseries.cpp", "csstricmp csstrnzcpy csstrnzcat csstrnlen csstrnlwr csstrtok csnzprintf"),
        *functions("tag_files/tag_files.cpp", "tag_name_strip_path"),
        *functions("tag_files/files.cpp", "file_reference_create file_reference_create_from_path "
                   "file_reference_add_directory file_reference_set_name file_is_readable file_read_into_buffer"),
        section("cseries/profile.cpp", "c_stop_watch::c_stop_watch()", "\n}"),
        *functions("cseries/profile.cpp", "c_stop_watch::start c_stop_watch::hold c_stop_watch::stop "
                   "c_stop_watch::get_current_delta c_stop_watch::total_elapsed_time_in_cycles"),
        section(files, "enum\n{\n\tDIRECTORY_SEPARATOR", "\n};"),
        section(files, "struct s_windows_file_reference_info :", "\n};"),
        section(files, "static __int64 file_timers", "\n};"),
        *functions(files, "file_error string_is_absolute_path file_location_get_full_path file_path_add_name "
                   "file_path_remove_name file_open file_close file_get_position file_set_position file_get_eof "
                   "file_read file_read_from_position"),
        section(cache, "enum\n{\n\tk_cache_file_structure_bsp_header_signature", "\n};"),
        section(cache, "char const *k_multiplayer_shared_scenario_tag =", 'char const *k_cache_file_extension = ".map";'),
        *functions(cache, "cache_file_offset_get_bits cache_file_offset_set_bits cache_file_offset_get_shared_type "
                   "cache_file_offset_set_shared_type cache_file_offset_make_not_shared cache_file_header_verify "
                   "cache_file_read compute_realtime_checksum tag_files_open tag_files_close"),
        section(maps, "#define THIS_FILE", "static s_cache_file_copy_globals cache_file_copy_globals;"),
        *functions(maps, "cache_files_initialize cache_files_dispose cache_files_delete_if_language_has_changed "
                   "cache_files_delete_if_build_number_has_changed cache_files_delete_all cached_map_files_delete "
                   "cached_map_files_open_all cached_map_file_get_shared cached_map_file_get cached_map_file_get_handle copy_and_strip_suffix canonicalize_map_path "
                   "cache_file_get_maximum_size cache_file_read_header_from_dvd cache_file_read_ex "
                   "cache_file_block_until_not_busy cache_requests_flush cache_file_close cache_file_open "
                   "cache_map_file_is_loaded cached_map_files_find_map cached_map_files_find_free_map "
                   "cached_map_file_get_size find_map_file_table_entry new_slot_is_better_fit "
                   "cached_map_file_get_shared_index map_names_are_equal cached_map_file_get_path_explicit_drive "
                   "cached_map_file_get_path cached_map_file_read_header"),
        section(maps, "bool cache_files_copy_map_start_only(", "\n\treturn halting;\n}"),
        "#undef THIS_FILE",
        section("main/loading.cpp", "struct s_main_loading_action\n{", "\n};"),
        *functions("main/loading.cpp", "main_loading_get_action main_loading_idle main_loading_is_idle"),
        section(helpers, "enum e_copy_position_state", "\n};"),
        section(helpers, "struct s_create_file_task\n{", "\n};"),
        section(helpers, "struct s_read_position_task\n{", "\n\tlong unused;\n};"),
        section(helpers, "struct s_close_file_task\n{", "\n};"),
        section(helpers, "struct s_set_file_size_task\n{", "\n};"),
        section(helpers, "struct s_get_file_size_task\n{", "\n};"),
        section(helpers, "struct s_async_flush_file_task\n{", "\n};"),
        section(helpers, "unsigned long k_maximum_async_read_size =", "k_maximum_async_write_size = 0x40000;"),
        *functions(helpers, "set_file_position report_io_error async_read_position_callback "
                   "verify_writeable_memory async_read_position async_compare_tasks_start async_compare_tasks "
                   "async_create_file_callback async_create_file async_write_position_callback async_write_position_ex "
                   "async_write_position async_copy_position_callback async_copy_position close_file_callback "
                   "async_close_file set_file_size_callback async_set_file_size get_file_size_callback async_get_file_size async_flush_file_callback async_flush_file"),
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
    for slot, offset, value, expected in (
        (4, 0x144, bytes(4), "111101"),       # checksum differs from the DVD
        (5, 0x188, bytes(8), "111110"),       # required shared creation date
        (5, 0x190, bytes(8), "111111"),       # unused dependency
        (0, 0, bytes(4), "011000"),           # unavailable multiplayer shared
        (3, 0x20, b"x" * 256, "111011"),      # unterminated cache path
        (4, 0x198, b"x" * 32, "111101"),      # unterminated name
        (5, 0x174, b"\\x02", "111110"),       # invalid bool representation
    ):
        with files[slot].open("r+b") as stream:
            stream.seek(offset)
            stream.write(value)
        inspect(expected)
        with files[slot].open("r+b") as stream:
            stream.write(headers[slot])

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
    exe = directory / ("file_reads.exe" if windows else "file_reads")
    flags = ["-D_CRT_SECURE_NO_WARNINGS"] if windows else ["-Wl,-rpath,$ORIGIN"]
    # sep27 writes a default-constructed header after resizing a slot.
    # Keep uninitialised stack bytes out of persistent files.
    subprocess.run([*compiler(), "-ftrivial-auto-var-init=zero", "-std=c++17", "-O2", "-msse2", "-fms-extensions", "-fasm-blocks",
                    "-DOPENH2_TEST_ASYNC", *sep27_cpp_flags(),
                    "-fuse-ld=lld", *flags, "-I", directory, "-I", BUILD / "source/SDL/include", "-I", "src",
                    "-I", SOURCE, "src/files/dvd.cpp", "src/files/utility_drive.cpp", "src/xbox/files.cpp",
                    "src/cache/retail.cpp", "src/cseries/async_io.cpp", "tests/file_reads.cpp", library, "-o", exe],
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
