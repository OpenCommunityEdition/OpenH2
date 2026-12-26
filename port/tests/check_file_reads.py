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
from check_x86 import check_image, compiler, sep27_section as section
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


def callers():
    # Leave out writable files, kernel threads, map copying and rendering.
    files = "tag_files/files_windows.cpp"
    cache = "cache/cache_files.cpp"
    maps = "cache/cache_files_windows.cpp"
    helpers = "cseries/async_helpers.cpp"
    return "\n".join([
        *functions("cseries/cseries.cpp", "csstrnzcpy csstrnzcat csstrnlen csstrnlwr csstrtok"),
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
        *functions(cache, "cache_file_offset_get_bits cache_file_offset_set_bits cache_file_offset_get_shared_type "
                   "cache_file_offset_set_shared_type cache_file_offset_make_not_shared cache_file_header_verify "
                   "cache_file_read"),
        section(maps, "enum\n{\n\tCACHE_FILE_PAGE_SIZE", "\n\tk_no_cached_map_file_index = NONE\n};"),
        section(maps, "struct s_cached_map_file\n{", "s_failed_map failed_maps[k_maximum_failed_maps_count];\n};"),
        section(maps, "static s_cache_file_globals cache_file_globals;", "\n"),
        *functions(maps, "cached_map_file_get cached_map_file_get_handle copy_and_strip_suffix canonicalize_map_path "
                   "cache_file_get_maximum_size cache_file_read_header_from_dvd cache_file_read_ex "
                   "cache_file_block_until_not_busy cache_requests_flush cache_file_close"),
        section("cseries/async.cpp", "static s_async_statistics volatile g_async_statistics", "\n"),
        *functions("cseries/async.cpp", "async_record_seek async_record_read"),
        section(helpers, "struct s_read_position_task\n{", "\n};"),
        section(helpers, "unsigned long k_maximum_async_read_size =", "\n"),
        *functions(helpers, "set_file_position report_io_error async_read_position_callback "
                   "verify_writeable_memory async_read_position"),
    ])


def check(directory, image):
    windows = sys.platform == "win32"
    output = BUILD / ("windows" if windows else "linux")
    library = output / "sdl" / ("Release/SDL3.lib" if windows else "libSDL3.so.0")
    runtime = output / ("SDL3.dll" if windows else library.name)
    shutil.copyfile(runtime, directory / runtime.name)
    (directory / "file_callers.inc").write_text(callers(), encoding="utf-8")
    exe = directory / ("file_reads.exe" if windows else "file_reads")
    flags = ["-D_CRT_SECURE_NO_WARNINGS"] if windows else ["-Wl,-rpath,$ORIGIN"]
    subprocess.run([*compiler(), "-std=c++17", "-O2", "-msse2", "-fms-extensions", "-fasm-blocks",
                    "-fno-operator-names", "-fdelayed-template-parsing",
                    "-fuse-ld=lld", *flags, "-I", directory, "-I", BUILD / "source/SDL/include", "-I", "src",
                    "-I", SOURCE, "src/files/dvd.cpp", "src/xbox/files.cpp",
                    "src/cache/retail.cpp", "tests/file_reads.cpp", library, "-o", exe], cwd=PORT, check=True)
    check_image(exe, sys.platform)
    data = fixture()
    # Leave a sector after the first 256 KiB callback in the last extent.
    size = 0x40000 + SECTOR
    struct.pack_into("<I", data, 34 * SECTOR + 3 * 64 + 8, size)
    struct.pack_into("<I", data, 42 * SECTOR + 8, size)
    data.extend(b"\xAD" * (size - 2 * SECTOR))
    path = directory / "fixture.iso"
    path.write_bytes(data)
    subprocess.run([exe, path, "--fixture"], cwd=directory, check=True)
    if path.read_bytes() != data:
        raise ValueError("The read-only fixture changed")
    if image:
        subprocess.run([exe, image.resolve()], cwd=directory, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        check(Path(temp), args.image)
