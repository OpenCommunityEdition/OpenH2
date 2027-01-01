"""Build TU 1.5 Debug and keep the sep27 integration checks separate."""

import hmac
import json
import os
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import native_cache
from boot_roots import roots
from boot_symbols import (CONFIGURATION, ENTRY, ROOT, TARGET, WINDOWS, check_machine, diagnostic, enum_headers,
                          function_name, inputs, manifest_units, read_symbols, source_index)
from check_x86 import check_image, compiler, tu_section, xbox_cpp_flags
from libraries import BUILD, make
from native_sources import (ASYNC, ASYNC_HELPERS, HOST, MANIFEST, PORT, SOURCE, TU_SOURCE, cache_startup,
                            file_paths, functions, input_startup, map_startup_functions, queue, saved_game_files, saved_game_io, unicode_strings,
                            section, sound_startup)


ENUMS = [
    ("e_user_interface_channel", "interface/user_interface_channel.h"),
    ("e_main_menu_entry_point", "interface/user_interface.h"),
    ("e_arbitration_status", "networking/logic/network_leaderboard.h"),
    ("e_player_selection_type", "networking/online/online_messaging_xbox.h"),
    ("e_online_player_feedback", "networking/online/online_friends_list_xbox.h"),
    ("e_main_menu_item", "interface/screens/screen_main_menu.h"),
    ("e_xbox_live_main_menu_item", "interface/screens/screen_xbox_live_main_menu.h"),
    ("e_sound_class_ducker", "sound/sound_classes.h"),
]
TU_MANIFEST = ROOT / "config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json"
TU_MEMORY = ["src/xbox/physical_memory.cpp", f"src/{TARGET}/physical_pages.cpp",
             "src/xbox/system_pages.cpp", f"src/{TARGET}/system_pages.cpp"]
TU_SYSTEM = f"src/{TARGET}/system.cpp"
TU_THREADS = [] if WINDOWS else ["src/linux/threads.cpp"]
TU_MATH = ["math/real_math.cpp", "math/matrix_math.cpp"]
XMEM = "src/xbox/xmem.cpp"
SIGNATURE = "src/xbox/secure_signature.cpp"
SEP27 = MANIFEST["sep27_verification"]
OUTPUT = BUILD / TARGET
PREINITIALIZE = "src/rasterizer/rasterizer_preinitialize.cpp"
INPUT = "src/input/input.cpp"
SOUND = "src/audio/sound_startup.cpp"
UNICODE = "src/text/unicode.cpp"
SAVED_FILES = "generated/saved_game_files.cpp"
SAVED_IO = "src/saved_games/saved_game_io.cpp"
PLAYER_STORAGE = "src/files/player_storage.cpp"
APPEARANCE = "generated/player_appearance.cpp"
SYSTEM_TIME = "src/cseries/system_time.cpp"
GPU_INPUT = "src/gpu/gpu_input.cpp"
PERIODIC = "math/periodic_functions.cpp"
CODE_PAGES = f"src/{TARGET}/code_pages.cpp"
TITLE_LAUNCH = "src/xbox/title_launch.cpp"
SHELL = "src/xbox/shell.cpp"
SHELL_STORAGE = "src/xbox/shell_storage.cpp"
PRECISION = "src/math/real_math.cpp"
FONT_GROUP = "text/font_group.cpp"
SYSTEM_MEMORY = "src/cseries/system_memory.cpp"
FILE_REFERENCES = "src/files/file_references.cpp"
FONT_FILES = "src/files/font_files.cpp"
LANGUAGE = "src/cseries/language.cpp"
STARTUP = [CODE_PAGES, SHELL, SHELL_STORAGE, PREINITIALIZE, INPUT, SOUND, SYSTEM_TIME, PRECISION, FILE_REFERENCES,
           FONT_FILES, LANGUAGE, SYSTEM_MEMORY, UNICODE, PLAYER_STORAGE, SAVED_IO]
CSERIES = "cseries/cseries.cpp"
RUNTIME_STATE = SEP27["replacements"]["cseries/runtime_state_windows.cpp"]
CSERIES_PARTIAL = "generated/cseries_partial.cpp"
PATHS_PARTIAL = "generated/file_paths.cpp"
PREFERENCES = "main/game_preferences.cpp"
TU_FONTS = [FONT_GROUP, FONT_FILES, "memory/hashtable.cpp"]
TU_STORAGE = [*MANIFEST["files"], SHELL_STORAGE, PLAYER_STORAGE, FILE_REFERENCES,
              PREFERENCES, SIGNATURE, ASYNC_HELPERS, "cseries/async_task_buffer.cpp", *TU_THREADS]
CSERIES_FUNCTIONS = {
    "cseries/threads_windows.cpp": "threads_initialize threads_dispose",
    CSERIES: ("cseries_initialize cseries_dispose csstrnzcat csstrnlen csstrnzcpy csstrtok csstrnlwr "
              "csnzprintf cvsnzprintf csstricmp get_language_suffix get_current_language_suffix get_language_display_name "
              "c_system_allocation::ALLOCATE c_system_allocation::DEALLOCATE "
              "c_normal_allocation::ALLOCATE c_normal_allocation::DEALLOCATE "
              "c_no_allocation::ALLOCATE c_no_allocation::DEALLOCATE"),
}

# Unresolved entry references from the first native x86 links. Use the
# linker spelling so a different overload cannot inherit a known gap.
ENTRY_GAPS = {
    "windows": {
        "?main_halt_and_catch_fire@@YAXXZ", "?main_loop@@YAXXZ", "?system_exit@@YAXH@Z",
    },
    "linux": {
        "_Z24main_halt_and_catch_firev", "_Z9main_loopv", "_Z11system_exiti",
    },
}


def check_port_sources(files):
    paths = {(PORT / name).resolve() for name in files}
    if len(paths) != len(files) or any(not path.is_relative_to(PORT / "src") for path in paths):
        raise ValueError("Expected unique port sources under port/src")


def tu_inputs():
    units = manifest_units(TU_MANIFEST, TU_SOURCE, "tu_object")
    if len(units) != 810 or units.get(ENTRY, {}).get("group") != "executable":
        raise ValueError("Review the TU 1.5 Debug manifest and entry")
    files = [*HOST, *TU_MEMORY, TU_SYSTEM, CODE_PAGES, TITLE_LAUNCH, XMEM, SIGNATURE,
             SHELL_STORAGE, PLAYER_STORAGE, SAVED_IO, FILE_REFERENCES, FONT_FILES, *TU_THREADS]
    check_port_sources(files)
    return units, files


def select_sources(units, host):
    if SEP27["entry"] != ENTRY or ENTRY not in units:
        raise ValueError("Expected the sep27 main unit")
    files = [*host, *STARTUP, *SEP27["replacements"].values(), f"src/{TARGET}/physical_pages.cpp"]
    for name in MANIFEST["sep27_memory"]:
        path = (PORT / name).resolve()
        if path.is_relative_to(SOURCE):
            if path.relative_to(SOURCE).as_posix() not in units:
                raise ValueError(name)
        else:
            files.append(name)
    check_port_sources(files)
    for path, replacement in SEP27["replacements"].items():
        units[path]["replacement"] = replacement
    return files


def check_abi(directory, flags):
    subprocess.run([*flags["cpp"], "-fsyntax-only", PORT / "tests/game_layout.cpp"], check=True)
    source = PORT / "tests/game_abi.cpp"
    caller = directory / "caller.o"
    test = directory / ("abi.exe" if WINDOWS else "abi")
    subprocess.run([*flags["cpp"], "-DGAME_CALLER", "-c", source, "-o", caller], check=True)
    options = [] if WINDOWS else ["-no-pie"]
    subprocess.run([*flags["native"], "-fuse-ld=lld", *options, source, caller, "-o", test], check=True)
    check_image(test, sys.platform)
    subprocess.run([test], cwd=directory, timeout=15, check=True)
    print("Verified x86 layout, callback dispatch, stack reuse and floating-point control")


def cseries_definitions(compiled=()):
    definitions = []
    if CSERIES not in compiled:
        definitions.append(section(CSERIES, "static c_system_allocation system_allocation;",
                                   "c_no_allocation *g_no_allocation = &no_allocation;"))
    for path, names in CSERIES_FUNCTIONS.items():
        if path not in compiled:
            definitions.extend(functions(path, names))
    return definitions


def path_definitions(compiled=()):
    definitions = []
    if "tag_files/files_windows.cpp" not in compiled:
        definitions.extend(file_paths())
    if "cache/cache_files.cpp" not in compiled:
        definitions.extend(functions("cache/cache_files.cpp", "cache_files_map_directory"))
    return definitions


def compile_partial(directory, cpp, name, definitions):
    source = directory / name
    source.parent.mkdir(exist_ok=True)
    source.write_text("\n".join(definitions), encoding="utf-8")
    target = directory / (source.stem + ".o")
    subprocess.run([*cpp, "-I", PORT / "src", "-c", source, "-o", target], check=True)
    check_machine(target)
    return target.name


def compile_cseries(directory, cpp, definitions, name=CSERIES_PARTIAL):
    return compile_partial(directory, cpp, name, [
        '#include <stdarg.h>', '#include <stdio.h>', '#ifndef _WIN32', '#define _vsnprintf vsnprintf', '#endif',
        '#include <wctype.h>', '#include "cseries/cseries.h"', '#include "cseries/debug_memory.h"',
        '#include "cseries/allocation.h"', '#include "cseries/cseries_system_memory.h"',
        '#include "cseries/profile.h"', '#include "cseries/threads.h"', '#include "files/utility_drive.h"',
        *definitions,
    ])


def sep27_includes(directory):
    (directory / "async_queue.inc").write_text(queue(), encoding="utf-8")
    (directory / "input_startup.inc").write_text(input_startup(), encoding="utf-8")
    (directory / "sound_startup.inc").write_text(sound_startup(), encoding="utf-8")
    (directory / "saved_game_io.inc").write_text(saved_game_io(), encoding="utf-8")
    (directory / "unicode.inc").write_text(unicode_strings(), encoding="utf-8")


def tu_game_state_layout(state):
    return [
        tu_section(state, "enum _game_state_test_option\n", "\n};"),
        tu_section(state, "struct game_state_header\n", "\n};"),
        tu_section(state, "struct s_game_state_globals\n", "\n};"),
        tu_section(state, "static s_game_state_globals game_state_globals;", "\n"),
    ]


def check_tu_time(directory, compiled, cpp):
    game = "game/game.cpp"
    (directory / "tu_time.inc").write_text("\n".join([
        tu_section("game/game_time.cpp", "struct game_time_globals_definition\n", "\n};"),
        tu_section(game, "#define THIS_FILE", "\n"),
        tu_section(game, "bool game_is_campaign(void)\n{"),
        tu_section(game, "static void game_tick_pulse_random_seed_deterministic("
                   "struct simulation_update const *update)\n{"),
    ]), encoding="utf-8")
    # Observe the TU save slots and headers without writing campaign data.
    state = "saved_games/game_state.cpp"
    (directory / "tu_checkpoints.inc").write_text("\n".join([
        "#undef THIS_FILE",
        tu_section(CSERIES, "#define THIS_FILE", "\n"),
        "#ifdef DEBUG", tu_section(CSERIES, "void *csmemcpy("), "#endif",
        "enum { " + tu_section(state, "NUMBER_OF_SAVED_GAME_FILES =", "\n") + " };",
        *tu_game_state_layout(state),
        tu_section(state, "void game_state_save(void)\n{"),
        tu_section(state, "void game_state_prepare_for_revert(void)\n{"),
    ]), encoding="utf-8")
    paths = ["main/main_time.cpp", "game/game_time.cpp", *TU_MATH, PERIODIC]
    check_tu_probe(directory, cpp, "tu_time", *(compiled[p] for p in paths))


def check_tu_audio(directory, cpp):
    # The complete manager still needs the platform sound implementation.
    # Keep its pitch calculation and the matrix operation together in the test.
    (directory / "tu_audio.inc").write_text("\n".join([
        tu_section("sound/sound_manager_internals.h", "static real const k_speed_of_sound =", ";"),
        tu_section("math/matrix_math.cpp", "real_vector3d *matrix4x3_transform_vector("),
        tu_section("sound/sound_manager.cpp", "real calculate_doppler_shift_cents(long closest_listener_index, "
                   "s_sound_location const *location)\n{"),
    ]), encoding="utf-8")
    check_tu_probe(directory, cpp, "tu_audio")


def check_tu_render(directory, cpp):
    render = "render/render.cpp"
    exposure = "rasterizer/xbox/rasterizer_xbox_autoexposure.cpp"
    (directory / "tu_render.inc").write_text("\n".join([
        tu_section(exposure, "c_rasterizer_autoexposure_settings::c_rasterizer_autoexposure_settings("),
        tu_section(exposure, "void c_rasterizer_autoexposure_settings::reset_to_default_state("),
        tu_section(render, "#define THIS_FILE", "\n"),
        tu_section(render, "double render_time_get(void)\n{"),
        tu_section(render, "static void render_frame_begin(long player_window_count)\n{"),
        tu_section(render, "void render_frame(long frame_type,"),
        tu_section(render, "void render_compute_split_screen_lod_parameters("),
        tu_section(render, "void render_scene_geometry(long collection_type,"),
    ]), encoding="utf-8")
    check_tu_probe(directory, cpp, "tu_render")


def check_tu_profiles(directory, cpp):
    # Keep the TU blocking wrappers. The fixture supplies their queue and
    # completion calls while the asynchronous file service still needs Xbox headers.
    profiles = "saved_games/player_profile.cpp"
    files = "saved_games/saved_game_files.cpp"
    players = "game/players.cpp"
    (directory / "tu_profiles.inc").write_text("\n".join([
        tu_section(players, "void player_appearance_initialize(s_player_appearance *player_appearance)\n{"),
        tu_section(players, "bool player_appearance_valid(s_player_appearance const *player_appearance)\n{"),
        tu_section(files, "bool saved_game_file_read_blocking(long saved_game_file_index, void *buffer, long size)\n{"),
        tu_section(files, "bool saved_game_file_write_blocking(long saved_game_file_index, wchar_t const *new_display_name,"
                    " void *buffer, long size)\n{"),
        tu_section(profiles, "#define THIS_FILE", "in_out_io_completion) : false;\n\n\treturn success;\n}"),
        tu_section(profiles, "void player_profile_initialize_default(s_player_profile *out_profile)\n{",
                   "success = saved_game_file_write_blocking(player_profile_index, profile->name, profile, "
                   "sizeof(s_player_profile));\n\n\treturn success;\n}"),
    ]), encoding="utf-8")
    (directory / "unicode.inc").write_text("\n".join([
        tu_section("text/unicode.cpp", "#define THIS_FILE", "\n"),
        *functions("text/unicode.cpp", "ustrnlen ustrnzcpy ustrnzcat", root=TU_SOURCE),
    ]), encoding="utf-8")
    unicode_object = directory / "tu_unicode.o"
    subprocess.run([*cpp, "-I", directory, "-c", PORT / "src/text/unicode.cpp", "-o", unicode_object], check=True)
    check_tu_probe(directory, cpp, "tu_profiles", unicode_object)
    return unicode_object


def check_tu_variants(directory, cpp, unicode_object):
    # The full units still need matchmaking_dialog_text.inl and xtl.h.
    variant = "saved_games/game_variant.cpp"
    hopper = "game/multiplayer_game_hopper.cpp"
    (directory / "tu_variants.inc").write_text("\n".join([
        tu_section("game/game_engine_util.cpp", "s_game_variant *build_default_game_variant("),
        tu_section(variant, "#define THIS_FILE", "\n"),
        tu_section(variant, "struct s_built_in_game_variant\n", "\n};"),
        tu_section(variant, "static s_built_in_game_variant const built_in_game_variant_table", "\n};"),
        tu_section(variant, "void build_built_in_game_variant_OLD_AND_BUSTED("),
        "#undef THIS_FILE",
        tu_section(hopper, "#define THIS_FILE", "\n"),
        tu_section(hopper, "enum\n{\n\t_map_id_cyclotron", "\n};"),
        tu_section(hopper, "struct s_default_map_name\n", "\n};"),
        tu_section(hopper, "struct s_default_playlist_entry\n", "\n};"),
        tu_section(hopper, "static s_default_map_name const k_default_map_names[]", "\n};"),
        tu_section(hopper, "static s_default_playlist_entry const k_free_for_all_playlist_entries[]",
                   "\n/* ---------- public code */"),
        *functions(hopper, "multiplayer_game_hopper_adjust_variant get_default_playlist "
                   "multiplayer_game_build_default_playlist", root=TU_SOURCE),
    ]), encoding="utf-8")
    check_tu_probe(directory, cpp, "tu_variants", unicode_object)


def tu_reads():
    verification = "cache/cache_file_verification.cpp"
    return "\n".join([
        tu_section("shell/shell.h", "#define BUILD_NUMBER", "\n"),
        "#ifdef DEBUG",
        tu_section(CSERIES, "void *csmemcpy("),
        tu_section(CSERIES, "void *csmemmove("),
        # TU defines these debug wrappers after undoing the C runtime macros.
        '#pragma push_macro("strlen")', "#undef strlen", tu_section(CSERIES, "unsigned int strlen_debug("),
        '#pragma pop_macro("strlen")',
        '#pragma push_macro("strncpy")', "#undef strncpy", tu_section(CSERIES, "char *strncpy_debug("),
        '#pragma pop_macro("strncpy")',
        '#pragma push_macro("strcmp")', "#undef strcmp", tu_section(CSERIES, "int strcmp_debug("),
        '#pragma pop_macro("strcmp")', "#endif",
        *functions(CSERIES, "csstrnzcpy csstrnlen csstrnzcat csstricmp csstrnlwr csstrtok csnzprintf cvsnzprintf", root=TU_SOURCE),
        "#undef THIS_FILE",
        # Only the layout checks need the private task types. Link their actual callbacks.
        tu_section(ASYNC_HELPERS, "struct s_read_position_task", "\n};"),
        tu_section(ASYNC_HELPERS, "enum e_copy_position_state", "\n};"),
        tu_section(ASYNC_HELPERS, "struct s_copy_position_task", "\n};"),
        tu_tag_files(startup_only=False),
        # Only the two tables normally extracted from the executable come from the test.
        "#undef THIS_FILE",
        tu_section(verification, "#define THIS_FILE", "/* ---------- globals */"),
        tu_section(verification, "static bool g_ignore_scenario_failures", "\n\treturn campaign;\n}"),
        "#undef THIS_FILE",
    ])


def tu_tag_files(*, startup_only):
    cache = "cache/cache_files.cpp"
    maps = "cache/cache_files_windows.cpp"
    # The shell test stops before map copies request textures and network services.
    windows = ([tu_section(maps, "/* ---------- headers */", "static s_cache_file_copy_globals cache_file_copy_globals;"),
                *map_startup_functions(TU_SOURCE)] if startup_only else ['#include "cache/cache_files_windows.cpp"'])
    return "\n".join([
        tu_section("tag_files/tag_files.cpp", "#define THIS_FILE", "\n"),
        tu_section("tag_files/tag_files.cpp", "char const *tag_name_strip_path("),
        "#undef THIS_FILE",
        tu_section(cache, "#define THIS_FILE", "\n"),
        tu_section(cache, "enum\n{\n\tk_cache_file_structure_bsp_header_signature", "\n};"),
        *functions(cache, "cache_file_offset_get_bits cache_file_offset_set_bits cache_file_offset_get_shared_type "
                   "cache_file_offset_set_shared_type cache_file_offset_make_not_shared", root=TU_SOURCE),
        tu_section(cache, "char const *k_cache_file_extension =", "\n"),
        tu_section(cache, "bool cache_file_header_verify("),
        "#undef THIS_FILE",
        tu_section(cache, "unsigned long compute_realtime_checksum("),
        *windows,
        "#undef THIS_FILE",
        '#include "cache/cache_file_dynamic.cpp"',
        *functions(cache, "tag_files_open tag_files_close", root=TU_SOURCE),
    ])


def tu_file_references():
    files = "tag_files/files.cpp"
    paths = "tag_files/files_windows.cpp"
    return "\n".join([
        tu_section(files, "#define THIS_FILE", "\n"),
        tu_section(files, "char file_location_volume_names[", ";"),
        "#ifdef DEBUG", tu_section(files, "file_reference_info *file_reference_get_info("), "#endif",
        *functions(files, "file_reference_create file_reference_create_from_path "
                   "file_reference_set_name file_reference_add_directory file_reference_get_fullpath "
                   "file_reference_get_name", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(paths, "#define THIS_FILE", "\n"),
        tu_section(paths, "enum\n{\n\tDIRECTORY_SEPARATOR", "\n};"),
        *functions(paths, "string_is_absolute_path file_location_get_full_path file_path_add_name "
                   "file_path_remove_name file_path_add_extension file_path_split", root=TU_SOURCE),
        "#undef THIS_FILE",
    ])


def tu_profile_io():
    profiles = "saved_games/player_profile.cpp"
    saves = "saved_games/saved_game_files.cpp"
    devices = "input/input_xbox.cpp"
    memory = "cseries/debug_memory.cpp"
    variants = "saved_games/game_variant.cpp"
    return "\n".join([
        tu_section(CSERIES, "#define THIS_FILE", "\n"),
        *functions(CSERIES, "get_language_display_name", root=TU_SOURCE),
        # TU undefines the Debug comparison macro before defining its wrapper.
        "#ifdef DEBUG",
        '#pragma push_macro("memcmp")', "#undef memcmp", tu_section(CSERIES, "int csmemcmp("),
        '#pragma pop_macro("memcmp")',
        '#pragma push_macro("strncmp")', "#undef strncmp", tu_section(CSERIES, "int strncmp_debug("),
        '#pragma pop_macro("strncmp")',
        *functions(CSERIES, "memmove_guarded", root=TU_SOURCE),
        "#endif", "#undef THIS_FILE",
        tu_file_references(),
        *functions("game/game_engine_util.cpp", "build_default_game_variant game_engine_variant_is_valid "
                   "game_engine_variant_validate", root=TU_SOURCE),
        tu_section(variants, "#define THIS_FILE", "\n"),
        tu_section(variants, "class c_game_variant_block\n", "\n};"),
        tu_section(variants, "struct s_game_variant_globals\n", "\n};"),
        tu_section(variants, "static s_game_variant_globals game_variant_globals;", "\n"),
        *functions(variants, "game_variants_initialize game_variants_dispose "
                   "game_variants_enumerate_available_to_controller game_variant_get "
                   "game_variant_get_blocking game_variant_get_by_name game_variant_write "
                   "game_variant_save_blocking game_variant_save_nonblocking game_variant_new", root=TU_SOURCE),
        "#undef THIS_FILE",
        *functions("game/players.cpp", "player_appearance_initialize player_appearance_valid", root=TU_SOURCE),
        *functions("interface/user_interface.cpp", "user_interface_delete_saved_game_file", root=TU_SOURCE),
        tu_section(profiles, "#define THIS_FILE", "static bool player_profile_write(long player_profile_index, "
                   "s_player_profile *profile);"),
        *functions(profiles, "player_profiles_initialize player_profiles_dispose "
                   "player_profiles_enumerate_available_to_controller player_profile_get player_profile_get_by_name "
                   "build_default_profile player_profile_read player_profile_fixup player_profile_initialize_default "
                   "player_profile_new player_profile_write player_profile_save_blocking player_profile_save_nonblocking",
                   root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(devices, "#define THIS_FILE", "key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];\n};"),
        tu_section(devices, "static s_input_globals input_globals;", "\n"),
        *functions(devices, "input_gamepad_has_memory_unit", root=TU_SOURCE),
        "#undef THIS_FILE",
        # Keep title I/O out of the isolated menu link.
        tu_section(saves, "/* ---------- headers */", "s_saved_game_files_globals g_saved_game_files_globals = { 0 };"),
        tu_section(saves, "c_saved_game_file_initializer::c_saved_game_file_initializer("),
        tu_section(saves, "c_saved_game_file_enumerator::c_saved_game_file_enumerator("),
        *functions(saves, "saved_game_get_checksum saved_game_generate_checksum saved_game_verify_checksum "
                   "find_and_create_directory_if_necessary wait_for_async_io_completion "
                   "saved_game_files_initialize saved_game_files_dispose saved_game_files_memory_initialize_internal "
                   "saved_game_files_memory_dispose_internal saved_game_files_memory_initialize "
                   "saved_game_is_default_from_saved_game_file_index "
                   "enumerated_index_from_saved_game_file_index memory_unit_from_saved_game_file_index "
                   "get_cached_saved_game_file_entry saved_game_files_memory_dispose "
                   "saved_game_file_get_path_to_enclosing_directory saved_game_file_get_auxilary_file_path "
                   "saved_game_file_read_auxilary_data_nonblocking saved_game_file_write_auxilary_data_nonblocking "
                   "saved_game_file_get_file_name get_saved_game_full_path saved_game_files_update "
                   "saved_game_files_make_up_to_date saved_game_files_dirty_tracked_files "
                   "memory_unit_has_changed enumerate_memory_unit saved_game_files_build_ascii_memory_unit_pathname "
                   "c_saved_game_file_initializer::add_saved_game_file c_saved_game_file_enumerator::next "
                   "saved_game_files_enumerate_available_to_controller saved_game_index_compare "
                   "saved_game_file_get_display_id parse_full_saved_game_display_name "
                   "saved_game_file_get_display_name build_saved_game_file_index type_from_saved_game_file_index "
                   "salt_from_saved_game_file_index saved_game_file_read_nonblocking saved_game_file_read_blocking "
                   "saved_game_files_get_last_error saved_game_files_set_last_error saved_game_files_reset_last_error "
                   "saved_game_files_initialize_from_main_menu enumerate_default_player_profiles "
                   "create_enumerated_saved_game_file saved_game_file_can_delete delete_enumerated_saved_game_file "
                   "get_saved_game_full_display_name "
                   "saved_game_files_get_certifiable_total_saved_game_files_count count_enumerated_profiles_in_mapfile "
                   "append_cached_saved_game_file_entry remove_cached_saved_game_file_entry saved_game_file_size "
                   "update_cached_saved_game_file_entry saved_game_get_display_prefix saved_game_file_fixup_index_post_delete "
                   "game_variant_get_file_type "
                   "saved_game_files_compute_storage_block_count saved_game_files_compute_storage_block_count_direct "
                   "saved_game_files_sufficient_storage_block_available saved_game_files_lock_file_for_metadata_update "
                   "must_synchronize_metadata_display_name_with_name saved_game_file_write_nonblocking "
                   "saved_game_file_write_blocking "
                   "saved_game_files_add_tracked_saved_game saved_game_files_refresh_tracked_saved_game "
                   "saved_game_files_remove_tracked_saved_game string_list_get_hardcoded_normal_string_by_language "
                   "get_hardcoded_default_player_profile_name_string get_hardcoded_player_profile_display_name_string "
                   "get_hardcoded_slayer_display_name_string get_hardcoded_koth_display_name_string "
                   "get_hardcoded_race_display_name_string get_hardcoded_oddball_display_name_string "
                   "get_hardcoded_juggernaut_display_name_string get_hardcoded_headhunter_display_name_string "
                   "get_hardcoded_ctf_display_name_string get_hardcoded_assault_display_name_string "
                   "get_hardcoded_territories_display_name_string get_hardcoded_playlist_display_name_string",
                   root=TU_SOURCE),
        "#undef GetCurrentThreadId",
        "#ifdef DEBUG",
        tu_section(memory, "struct s_xbox_memory_globals\n", "\n};"),
        tu_section(memory, "s_xbox_memory_globals xbox_memory_globals =", "\n"),
        *functions(memory, "debug_xbox_memory_consumer", root=TU_SOURCE),
        "#endif",
        "#undef THIS_FILE",
    ])


def tu_game_state_files(startup=False):
    state = "saved_games/game_state_xbox.cpp"
    end = "static s_xbox_game_state_globals xbox_game_state_globals;"
    names = ("game_state_allocate_buffer game_state_free_buffer game_state_create_or_open_file game_state_close_file "
             "game_state_yield_until_done game_state_idle_save_game_block game_state_terminate_save_game_block")
    start = "/* ---------- headers */" if startup else "#define THIS_FILE"
    if not startup:
        names += (" game_state_write_to_file game_state_read_from_file game_state_file_is_valid"
                  " game_state_get_persistent_storage_path game_state_persistent_storage_exists"
                  " game_state_read_header_from_persistent_storage_nonblocking"
                  " game_state_write_to_persistent_storage_nonblocking")
    return "\n".join([tu_section(state, start, end), *functions(state, names, root=TU_SOURCE), "#undef THIS_FILE"])


def tu_game_state_startup():
    # Keep map callbacks and persistent saves out of the isolated startup link.
    state = "saved_games/game_state.cpp"
    return "\n".join([
        tu_section(state, "/* ---------- headers */", "static s_game_state_globals game_state_globals;"),
        *functions(state, "game_state_initialize game_state_dispose game_state_malloc game_state_allocation_record "
                   "c_gamestate_allocation::ALLOCATE c_gamestate_allocation::DEALLOCATE game_state_restore_internal",
                   root=TU_SOURCE),
        "#undef THIS_FILE",
        # Keep both private counts in the combined test and check that they agree.
        "#define NUMBER_OF_SAVED_GAME_FILES XBOX_SAVED_GAME_FILE_COUNT",
        tu_game_state_files(startup=True),
        "#undef NUMBER_OF_SAVED_GAME_FILES",
        "static_assert(int(NUMBER_OF_SAVED_GAME_FILES) == int(XBOX_SAVED_GAME_FILE_COUNT));",
    ])


def check_tu_reads(directory, compiled, flags, sdl, library, unicode_object):
    cpp = flags["cpp"]
    state = "saved_games/game_state.cpp"
    (directory / "tu_state_files.inc").write_text("\n".join([
        tu_section(state, "#define THIS_FILE", "\n"),
        tu_section(state, "enum\n{\n\tk_game_state_cpu_size", "\n};"),
        *tu_game_state_layout(state),
        *functions(state, "game_state_read_persistent_storage_header_nonblocking "
                   "game_state_write_to_persistent_storage_blocking game_state_make_valid_persistent_storage",
                   root=TU_SOURCE),
        "#undef THIS_FILE", "#define NUMBER_OF_SAVED_GAME_FILES XBOX_SAVED_GAME_FILE_COUNT",
        tu_game_state_files(), "#undef NUMBER_OF_SAVED_GAME_FILES",
        "static_assert(int(NUMBER_OF_SAVED_GAME_FILES) == int(XBOX_SAVED_GAME_FILE_COUNT));",
    ]), encoding="utf-8")
    (directory / "tu_storage.inc").write_text(tu_profile_io(), encoding="utf-8")
    (directory / "tu_metadata.inc").write_text(
        tu_section("saved_games/saved_game_files.cpp", "bool saved_game_create_metadata_image("), encoding="utf-8")
    game = "game/game.cpp"
    shell = "shell/shell.cpp"
    (directory / "tu_campaign_load.inc").write_text("\n".join([
        "#ifdef DEBUG", tu_section("scenario/scenario.cpp", "#define THIS_FILE", "\n"),
        *functions("scenario/scenario.cpp", "global_scenario_get", root=TU_SOURCE),
        "#undef THIS_FILE", "#endif",
        tu_section(CSERIES, "extern char const g_zero_buffer[", "\n"),
        tu_section(shell, "struct s_compatible_build\n", "\n};"),
        tu_section(shell, "static s_compatible_build const k_compatible_builds[]", "\n};"),
        *functions(shell, "shell_build_string_is_compatible", root=TU_SOURCE),
        tu_section(game, "#define THIS_FILE", "\n"),
        tu_section(game, "enum\n{\n\tk_maximum_structure_bsps", "\n};"),
        *functions(game, "game_is_campaign game_options_verify game_options_match", root=TU_SOURCE),
        "#undef THIS_FILE", tu_section(state, "#define THIS_FILE", "\n"),
        tu_section(state, "bool recover_saved_games_hack;", "\n"),
        tu_section(state, "static bool const k_tracked_build", "\n"),
        *functions(state, "game_state_save game_state_query_persistent_storage_header "
                   "game_state_read_persistent_snapshot game_state_header_valid game_state_header_matches game_state_verify "
                   "game_state_header_prepare_to_load game_state_try_and_load_from_persistent_storage", root=TU_SOURCE),
        "#undef THIS_FILE", tu_section("main/main_game.cpp", "#define THIS_FILE", "\n"),
        *functions("main/main_game.cpp", "main_game_campaign_loaded", root=TU_SOURCE),
        "#undef THIS_FILE",
    ]), encoding="utf-8")
    (directory / "tu_reads.inc").write_text(tu_reads(), encoding="utf-8")
    exe = directory / ("tu_reads.exe" if WINDOWS else "tu_reads")
    paths = ["cache/physical_memory_map.cpp", "cseries/sort.cpp", "cseries/threads_windows.cpp",
             "saved_games/playlist.cpp", "saved_games/saved_game_files_async_windows.cpp", SAVED_IO,
             *TU_MEMORY, *TU_STORAGE, TU_SYSTEM, "memory/data_compress.cpp", "memory/memory_pool.cpp",
             "zlib/blam_zlib_memory.cpp"]
    paths.extend(path for path in compiled if path.startswith("zlib/") and path.endswith(".c") and path != "zlib/zip.c")
    # Only this worker test can reject a resize after a real file open.
    files = "src/xbox/files.cpp"
    test_files = directory / "test_files.o"
    subprocess.run([*flags["native"], "-Dutility_file_resize=test_utility_file_resize", "-c", PORT / files,
                    "-o", test_files], check=True)
    # Simulate low space and interrupted writes and removals only in the isolated worker.
    drive = "src/files/utility_drive.cpp"
    test_drive = directory / "test_drive.o"
    subprocess.run([*flags["native"], "-DOPENH2_TEST_PROFILE_PUBLISH", "-Dprivate_disk_space=measured_disk_space",
                    "-Dprivate_file_delete=remove_test_file", "-c", PORT / drive, "-o", test_drive], check=True)
    worker = {**compiled, files: test_files, drive: test_drive}
    objects = [worker[path] for path in paths]
    objects.append(unicode_object)
    for source in (PORT / "tests/tu_async.cpp", PORT / "tests/tu_reads.cpp"):
        target = directory / (source.stem + ".o")
        subprocess.run([*cpp, "-DOPENH2_TEST_ASYNC", "-I", directory, "-I", PORT / "src", "-I", sdl / "include",
                        "-c", source, "-o", target], check=True)
        objects.append(target)
    subprocess.run([*link_command(), *objects, library, "-o", exe], check=True)
    check_image(exe, sys.platform)
    subprocess.run([sys.executable, PORT / "tests/check_tu_reads.py", exe], check=True)


def check_tu_probe(directory, cpp, name, *objects):
    exe = directory / (name + ".exe" if WINDOWS else name)
    inputs = ["-x", "none", *objects] if objects else []
    options = [] if WINDOWS else ["-no-pie", "-Wl,--gc-sections"]
    subprocess.run([*cpp, "-I", directory, PORT / f"tests/{name}.cpp", *inputs,
                    "-fuse-ld=lld", *options, "-o", exe], check=True)
    check_image(exe, sys.platform)
    subprocess.run([sys.executable, PORT / f"tests/check_{name}.py", exe], timeout=30, check=True)


def check_tu_callers(directory, objects, flags, sdl, library, runtime):
    cpp = flags["cpp"]
    # Use complete game objects where possible. Smaller tests isolate the helpers they need.
    compiled = {path: directory / obj for obj, path in objects.items()}
    (directory / "tu_memset.inc").write_text("\n".join([
        tu_section(CSERIES, "enum\n{\n\tMAXIMUM_MEMCPY_SIZE", "\n};"),
        tu_section(CSERIES, "#define THIS_FILE", "\n"),
        "#ifdef DEBUG", tu_section(CSERIES, "void *csmemset(", "\n}"), "#endif",
    ]), encoding="utf-8")
    loop = "main/main.cpp"
    (directory / "tu_loop.inc").write_text("\n".join([
        tu_section(loop, "/* ---------- headers */", "static s_main_globals main_globals = { false };"),
        *functions(loop, "main_loop main_loop_enter main_loop_body main_loop_exit main_exit_game "
                   "main_time_halted main_verify_memory", root=TU_SOURCE),
    ]), encoding="utf-8")
    check_tu_probe(directory, cpp, "tu_loop")
    check_tu_time(directory, compiled, cpp)
    check_tu_audio(directory, cpp)
    check_tu_render(directory, cpp)
    unicode_object = check_tu_profiles(directory, cpp)
    check_tu_variants(directory, cpp, unicode_object)
    shutil.copyfile(runtime, directory / runtime.name)
    check_tu_reads(directory, compiled, flags, sdl, library, unicode_object)
    check_tu_shell(directory, compiled, cpp, sdl, library, unicode_object, "-DNDEBUG" in cpp)


def tu_sound_startup():
    # Keep the TU allocation and release chain together, up to the device call.
    manager = "sound/sound_manager.cpp"
    console = "main/console.cpp"
    playback = "sound/sound_playback_controller.cpp"
    loops = "sound/looping_sound_manager.cpp"
    effects = "sound/sound_effect_manager.cpp"
    voices = "sound/sound_voice_manager.cpp"
    return "\n".join([
        tu_section(CSERIES, "static c_normal_allocation normal_allocation", ";"),
        tu_section(CSERIES, "c_normal_allocation *g_normal_allocation", ";"),
        *functions(CSERIES, "memory_set_protection c_normal_allocation::ALLOCATE "
                   "c_normal_allocation::DEALLOCATE", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(console, "#define THIS_FILE", "\n"),
        tu_section(console, "s_status_line *g_status_line_head =", "s_status_line *g_status_line_tail = NULL;"),
        "#define status_lines_initialize console_status_lines_initialize",
        *functions(console, "status_line_add_single status_lines_initialize", root=TU_SOURCE),
        "#undef status_lines_initialize",
        "#undef THIS_FILE",
        entry_lruv_cache(TU_SOURCE),
        entry_sound_cache(TU_SOURCE),
        *functions("shell/shell.cpp", "shell_application_type", root=TU_SOURCE),
        tu_section(manager, "#define THIS_FILE", "\n"),
        tu_section(manager, "static long g_sound_manager_reference_count",
                   "s_sound_manager_globals *g_sound_manager_globals = NULL;"),
        *functions(manager, "channel_get sound_initialize sound_dispose sound_manager_get_flip_flop", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(playback, "#define THIS_FILE", "\n"),
        tu_section(playback, "s_data_array *g_sound_playback_controller_data =",
                   "c_sound_playback_controller *g_default_playback_controller = NULL;"),
        *functions(playback, "c_sound_playback_controller::initialize c_sound_playback_controller::get_identifier "
                   "sound_playback_controllers_initialize sound_playback_controllers_dispose", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(loops, "/* ---------- headers */", "bool can_play_details() const;\n};"),
        tu_section(loops, "s_data_array *g_looping_sound_data;", ";"),
        *functions(loops, "looping_sound_initialize looping_sound_dispose", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(effects, "/* ---------- headers */", "s_sound_effect_definition const *sound_effect_definition;\n};"),
        tu_section(effects, "s_data_array *g_sound_effect_data;", ";"),
        *functions(effects, "sound_effect_manager_initialize sound_effect_manager_dispose", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(voices, "/* ---------- headers */", "s_data_array *g_voice_data;"),
        *functions(voices, "sound_voice_manager_initialize sound_voice_manager_dispose", root=TU_SOURCE),
    ])


def tu_launch_environment(folder, *, partial=False):
    from font_files import font_file, font_image
    from test_retail_inventory import fixture

    folder.mkdir(exist_ok=True)
    image = folder / "fixture.iso"
    if partial:
        image.write_bytes(fixture([(b"font_table.txt", b"two one two"),
                                   (b"one", font_file(10, 0)), (b"two", font_file(11, 1))]))
    else:
        image.write_bytes(font_image())
    env = dict(os.environ, OPENH2_RETAIL_ISO=str(image), OPENH2_UTILITY_ROOT=str(folder),
               OPENH2_PLAYER_ROOT=str(folder), OPENH2_LAUNCH_TITLE="",
               OPENH2_TEST_TU_FONTS="partial" if partial else "full", OPENH2_TEST_MAP_SLOTS="000000")
    env.pop("OPENH2_TEST_NO_UTILITY", None)
    return env


def check_tu_font_startup(restart, suffix, retail=None):
    from font_files import check_copies

    with tempfile.TemporaryDirectory() as temp:
        env = tu_launch_environment(Path(temp))
        if retail is not None:
            env["OPENH2_TEST_TU_FONTS"] = "retail"
            env["OPENH2_RETAIL_ISO"] = str(retail)
        result = subprocess.run([restart, "fonts", suffix], env=env, cwd=restart.parent,
                                timeout=20, check=True, stdout=subprocess.PIPE, text=True)
        if result.stdout.splitlines() != ["TU system_exit verified"] * 2:
            raise ValueError(f"Unexpected TU font startup or restart for {suffix or 'English'}")
        check_copies(Path(env["OPENH2_RETAIL_ISO"]), Path(temp), "_" + suffix if suffix else "")


def check_tu_debug_memory(directory, compiled, cpp, sdl, library, unicode_object):
    paths = ["shell/shell.cpp", "sound/sound_xbox_shell.cpp", TITLE_LAUNCH,
             CSERIES, "cseries/debug_memory.cpp", "cseries/cseries_system_memory.cpp",
             "cseries/runtime_state.cpp", "cseries/runtime_state_windows.cpp", "cache/physical_memory_map.cpp",
             "memory/constant_pool.cpp", "memory/memory_pool.cpp", "memory/data.cpp",
             "memory/crc.cpp", CODE_PAGES, TU_SYSTEM, XMEM, *TU_MEMORY, *TU_MATH, *TU_STORAGE,
             "cseries/async.cpp", *TU_FONTS]
    exe = directory / ("tu_debug_memory.exe" if WINDOWS else "tu_debug_memory")
    # Supply only the OS byte counters in this test copy. Keep TU's tracked totals.
    system = directory / "memory_counters.o"
    subprocess.run([*cpp, "-Dsystem_memory_status=test_memory_status", "-c",
                    TU_SOURCE / "cseries/cseries_windows.cpp", "-o", system], check=True)
    test = directory / "tu_debug_memory.o"
    subprocess.run([*cpp, "-I", directory, "-I", PORT / "src", "-I", sdl / "include", "-c",
                    PORT / "tests/tu_debug_memory.cpp", "-o", test], check=True)
    subprocess.run([*link_command(), *(compiled[p] for p in paths), directory / "restart_entry.o",
                    directory / "shell_threads.o", directory / "entry_maps.o", system, test, unicode_object, library, "-o", exe], check=True)
    check_image(exe, sys.platform)
    with tempfile.TemporaryDirectory() as temp:
        env = tu_launch_environment(Path(temp))
        dump = Path(temp) / "heap_dump.txt"
        dump.write_bytes(b"old report\n")
        subprocess.run([exe, env["OPENH2_RETAIL_ISO"], temp], env=env, cwd=temp, timeout=15, check=True)
        report = dump.read_bytes()
        if (b"old report" in report or report.count(b"Total Allocated: 1024 bytes") != 2 or
                report.count(b"current sizes: 1024 bytes") != 2 or
                report.count(b"XAPI/shell") != 2 or report.count(b"system debug memory/load") != 2):
            raise ValueError("unexpected TU memory report")


def tu_voice_memory():
    voice = "networking/online/voice_xbox.cpp"
    game = "main/main_game.cpp"
    return "\n".join([
        tu_section(game, "#define THIS_FILE", "\n"),
        *functions(game, "map_memory_configuration_is_campaign map_memory_configuration_is_online_campaign "
                   "map_memory_configuration_is_coop_campaign", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section(voice, "#define THIS_FILE", "\n};"),
        tu_section(voice, "struct s_voice_interface_globals\n", "\n};"),
        tu_section(voice, "s_voice_interface_globals g_voice_interface_globals;", "\n"),
        tu_section(voice, "static c_physical_memory_allocation g_voice_memory_pool_allocation", ";"),
        *functions(voice, "voice_memory_allocate voice_memory_size voice_memory_free voice_memory_initialize "
                   "voice_memory_dispose voice_memory_initialize_y_menu voice_memory_dispose_y_menu "
                   "voice_initialize_voice_engine voice_dispose_voice_engine voice_prepare_fpu voice_restore_fpu",
                   root=TU_SOURCE),
    ])


def check_tu_shell(directory, compiled, cpp, sdl, library, unicode_object, release):
    sys.path.insert(0, str(PORT / "tests"))
    from font_files import check_copies, check_warm_copies
    from tag_files import check_slot_headers

    paths = ["cache/physical_memory_map.cpp", *TU_MEMORY]
    (directory / "tu_memcpy.inc").write_text("\n".join([
        "#ifdef DEBUG", tu_section(CSERIES, "void *csmemcpy("), "#endif",
    ]), encoding="utf-8")
    exe = directory / ("tu_memory.exe" if WINDOWS else "tu_memory")
    options = ["-Wl,/largeaddressaware"] if WINDOWS else ["-no-pie"]
    subprocess.run([*cpp, "-I", PORT / "src", "-I", directory, PORT / "tests/tu_physical_memory.cpp",
                    "-x", "none", *(compiled[p] for p in paths), compiled["cseries/cseries_system_memory.cpp"],
                    "-fuse-ld=lld", *options, "-o", exe], check=True)
    check_image(exe, sys.platform)
    subprocess.run([exe], cwd=directory, timeout=15, check=True)

    runtime_paths = [CODE_PAGES, "cseries/runtime_state.cpp",
                     "cseries/runtime_state_windows.cpp", "memory/crc.cpp", "memory/data.cpp"]
    paths.extend([ENTRY, "shell/shell.cpp", CSERIES, "cseries/cseries_system_memory.cpp", TITLE_LAUNCH,
                  "sound/sound_xbox_shell.cpp", *TU_MATH, *runtime_paths])
    (directory / "tu_strings.inc").write_text("\n".join([
        tu_section(CSERIES, "char *csstrnzcat(", "\n}"),
        tu_section(CSERIES, "unsigned int csstrnlen(", "\n}"),
        "#ifdef DEBUG", tu_section(CSERIES, "#undef stricmp\n#undef strcmp", "\n}"),
        tu_section(CSERIES, "char *strncpy_debug(", "\n}"), "#endif",
    ]), encoding="utf-8")
    (directory / "tu_system.inc").write_text("\n".join([
        "#ifdef DEBUG", "#undef memcmp", tu_section(CSERIES, "int csmemcmp("),
        tu_section(CSERIES, "void *csmemmove("), "#endif",
        *functions(CSERIES, "csstrnzcpy csnzprintf cvsnzprintf", root=TU_SOURCE),
    ]), encoding="utf-8")
    (directory / "tu_data.inc").write_text("\n".join([
        tu_section(CSERIES, "char temporary[", ";"),
        tu_section(CSERIES, "static c_no_allocation no_allocation", ";"),
        tu_section(CSERIES, "c_no_allocation *g_no_allocation", ";"),
        tu_section(CSERIES, "void *c_no_allocation::ALLOCATE(", "\n}"),
        tu_section(CSERIES, "void c_no_allocation::DEALLOCATE(", "\n}"),
    ]), encoding="utf-8")
    (directory / "tu_sound_startup.inc").write_text(tu_sound_startup(), encoding="utf-8")
    sound = directory / ("tu_sound_startup.exe" if WINDOWS else "tu_sound_startup")
    sound_paths = [*TU_MEMORY, *runtime_paths, "sound/sound_preferences.cpp", "cache/physical_memory_map.cpp",
                   "cseries/cseries_system_memory.cpp"]
    subprocess.run([*cpp, "-I", directory, PORT / "tests/tu_sound_startup.cpp", "-x", "none",
                    *(compiled[p] for p in sound_paths), "-fuse-ld=lld", *options, "-o", sound], check=True)
    check_image(sound, sys.platform)
    subprocess.run([sound], cwd=directory, timeout=15, check=True)

    system = directory / ("tu_system.exe" if WINDOWS else "tu_system")
    system_paths = ["cseries/cseries_windows.cpp", "cseries/cseries_system_memory.cpp", TU_SYSTEM, *TU_MEMORY,
                    "cseries/threads_windows.cpp", *TU_THREADS]
    subprocess.run([*cpp, "-I", directory, PORT / "tests/tu_system.cpp", PORT / "tests/tu_threads.cpp", "-x", "none",
                    *(compiled[p] for p in system_paths), "-fuse-ld=lld", *options, "-o", system], check=True)
    check_image(system, sys.platform)
    subprocess.run([system], cwd=directory, timeout=15, check=True)

    # Both entry tests observe the two empty lifecycle hooks. Keep the worker's thread calls intact.
    subprocess.run([*cpp, "-Dthreads_initialize=tu_threads_initialize", "-Dthreads_dispose=tu_threads_dispose",
                    "-c", TU_SOURCE / "cseries/threads_windows.cpp", "-o", directory / "shell_threads.o"], check=True)
    paths.extend([TU_SYSTEM, *TU_STORAGE, "cseries/async.cpp", *TU_FONTS])
    animation = "cache/xbox_animation_cache.cpp"
    (directory / "tu_state_startup.inc").write_text(tu_game_state_startup(), encoding="utf-8")
    (directory / "tu_cache.inc").write_text("\n".join([
        entry_font_cache(TU_SOURCE),
        tu_section(animation, "/* ---------- headers */", "c_animation_cache_profile g_animation_cache_profile_data;"),
        "#ifdef OPENH2_TEST_RESTART",
        *functions(animation, "animation_cache_memory_initialize animation_cache_memory_dispose "
                   "animation_cache_open animation_cache_close animation_cache_flush animation_cache_in_use",
                   root=TU_SOURCE),
        "#endif",
        *functions(animation, "animation_cache_new animation_cache_delete animation_cache_locked_block_proc "
                   "animation_cache_delete_block_proc wait_for_task_to_complete", root=TU_SOURCE),
        "#undef THIS_FILE",
    ]), encoding="utf-8")
    (directory / "tu_paths.inc").write_text("\n".join([
        tu_file_references(),
        *functions("saved_games/saved_game_files.cpp", "saved_game_file_get_file_name", root=TU_SOURCE),
        tu_section("tag_files/files.cpp", "#define THIS_FILE", "\n"),
        *functions("tag_files/files.cpp", "file_reference_copy find_files", root=TU_SOURCE),
        "#undef THIS_FILE",
        tu_section("cache/cache_files.cpp", "char const *cache_files_map_directory("),
    ]), encoding="utf-8")
    (directory / "entry_maps.inc").write_text(tu_tag_files(startup_only=True), encoding="utf-8")
    exe = directory / ("tu_entry.exe" if WINDOWS else "tu_entry")
    entry_test = [*cpp, "-I", directory, "-I", PORT / "src", "-I", sdl / "include"]
    subprocess.run([*entry_test, "-Dtag_files_open=host_tag_files_open", "-Dtag_files_close=host_tag_files_close",
                    "-c", PORT / "tests/tag_files.cpp", "-o", directory / "entry_maps.o"], check=True)
    subprocess.run([*entry_test, "-c", PORT / "tests/tu_entry.cpp",
                    "-o", directory / "tu_entry.o"], check=True)
    # Only the standalone entry test injects allocator failures. Keep the original system allocator behind it.
    memory = "cseries/cseries_system_memory.cpp"
    subprocess.run([*cpp, "-Dsystem_malloc=entry_system_malloc", "-Dsystem_free=entry_system_free",
                    "-c", TU_SOURCE / memory, "-o", directory / "entry_memory.o"], check=True)
    subprocess.run([*link_command(), *(compiled[p] for p in paths if p != memory), "entry_memory.o",
                    "tu_entry.o", "shell_threads.o", "entry_maps.o",
                    unicode_object, library, "-o", exe],
                   cwd=directory, check=True)
    check_image(exe, sys.platform)
    env = dict(os.environ, OPENH2_RETAIL_ISO=str(directory / "missing.iso"),
               OPENH2_UTILITY_ROOT="", OPENH2_PLAYER_ROOT="")
    failure = subprocess.run([exe], env=env, cwd=directory, timeout=15, capture_output=True, text=True)
    if failure.returncode != 1 or failure.stdout or "cannot open OPENH2_RETAIL_ISO" not in failure.stderr:
        raise ValueError("TU entry did not reject the missing disc before startup")

    def launch(env):
        result = subprocess.run([exe], env=env, cwd=directory, timeout=15, check=True, stdout=subprocess.PIPE, text=True)
        if result.stdout.strip() != "TU system_exit verified":
            raise ValueError(f"TU {env['OPENH2_TEST_ENTRY']} launch did not verify disposal")

    for mode, title in (("normal", ""), ("normal", "XDEMOS"), ("reject", "xdemos"), ("fault", "")):
        partial = mode == "normal" and not title
        # Keep only the small alternate disc for the later restart test.
        with tempfile.TemporaryDirectory() as temp:
            env = tu_launch_environment(directory / "normal" if partial else Path(temp), partial=partial)
            if partial:
                env.update(OPENH2_UTILITY_ROOT="", OPENH2_PLAYER_ROOT="")
            env.update(OPENH2_TEST_ENTRY=mode, OPENH2_LAUNCH_TITLE=title)
            launch(env)
            if mode == "normal" and not partial:
                env["OPENH2_TEST_TU_FONTS"] = "warm"
                image = Path(env["OPENH2_RETAIL_ISO"])
                check_warm_copies(image, Path(temp), lambda: launch(env), "_jpn")
                check_slot_headers(Path(temp), image, lambda slots: launch(dict(env, OPENH2_TEST_MAP_SLOTS=slots)))
    print("Verified TU tag file startup with temporary, cold and warm map slots")
    for index in range(1, 10):
        with tempfile.TemporaryDirectory() as temp:
            env = tu_launch_environment(Path(temp))
            launch(dict(env, OPENH2_TEST_ENTRY=f"cache-{index}"))
    print("Verified TU font and animation cache startup, nine allocation failures and pending text reads")
    print("Verified TU shell order, storage, runtime state, title launch, sound memory, allocator routing, readiness, fault and disposal")

    # Give only this test copy of the entry a callable name. Keep the original
    # game object and standalone launches above unchanged.
    restart = directory / ("tu_restart.exe" if WINDOWS else "tu_restart")
    subprocess.run([*cpp, "-Dmain=tu_main", "-c", TU_SOURCE / ENTRY,
                    "-o", directory / "restart_entry.o"], check=True)
    if not release:
        check_tu_debug_memory(directory, compiled, cpp, sdl, library, unicode_object)
    subprocess.run([*entry_test, "-DOPENH2_TEST_RESTART",
                    "-c", PORT / "tests/tu_entry.cpp", "-o", directory / "restart.o"], check=True)
    (directory / "tu_voice.inc").write_text(tu_voice_memory(), encoding="utf-8")
    subprocess.run([*cpp, "-I", directory, "-c", PORT / "tests/tu_voice.cpp",
                    "-o", directory / "voice.o"], check=True)
    geometry = "cache/xbox_geometry_cache.cpp"
    (directory / "tu_geometry.inc").write_text("\n".join([
        tu_section(geometry, "/* ---------- headers */", "s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];"),
        *functions(geometry, "geometry_cache_new geometry_cache_delete geometry_cache_memory_initialize "
                   "geometry_cache_memory_dispose geometry_cache_open geometry_cache_close geometry_cache_in_use "
                   "geometry_cache_block_delete geometry_cache_flush geometry_cache_flush_tag "
                   "geometry_cache_usage_block_proc geometry_cache_locked_block_proc geometry_cache_delete_block_proc",
                   root=TU_SOURCE),
        "#undef THIS_FILE",
    ]), encoding="utf-8")
    subprocess.run([*cpp, "-I", directory, "-c", PORT / "tests/tu_geometry.cpp",
                    "-o", directory / "geometry.o"], check=True)
    paths.extend([XMEM, "memory/memory_pool.cpp", "cache/texture_cache.cpp"])
    subprocess.run([*link_command(), *(compiled[p] for p in paths if p != ENTRY),
                    "voice.o", "geometry.o", "restart_entry.o", "restart.o", "shell_threads.o", "entry_maps.o", unicode_object,
                    library, "-o", restart], cwd=directory, check=True)
    check_image(restart, sys.platform)
    if release:
        # The real early exit must preserve the occupied page and prevent shell startup.
        failure = subprocess.run([restart, "occupied"], env=tu_launch_environment(directory / "occupied"),
                                 cwd=directory, timeout=20, capture_output=True, text=True)
        if (failure.returncode != 1 or failure.stdout.strip() != "TU reservation failure verified" or
                "initial physical allocation failed" not in failure.stderr):
            raise ValueError(f"Unexpected TU reservation failure: {failure}")
        print("Verified Release termination before shell startup with the occupied page intact")
    for suffix in ("", "jpn", "kor", "cht"):
        check_tu_font_startup(restart, suffix)
        if "OPENH2_TEST_ISO" in os.environ:
            check_tu_font_startup(restart, suffix, Path(os.environ["OPENH2_TEST_ISO"]).resolve())
    print("Verified TU four font tables on startup and restart", flush=True)
    with tempfile.TemporaryDirectory() as temp:
        env = tu_launch_environment(Path(temp))
        env["OPENH2_TEST_PARTIAL_ISO"] = str(directory / "normal" / "fixture.iso")
        if "OPENH2_TEST_ISO" in os.environ:
            env["OPENH2_TEST_TU_FONTS"] = "retail"
            env["OPENH2_RETAIL_ISO"] = str(Path(os.environ["OPENH2_TEST_ISO"]).resolve())
        result = subprocess.run([restart], env=env, cwd=directory, timeout=20, check=True,
                                stdout=subprocess.PIPE, text=True)
        if result.stdout.splitlines() != ["TU system_exit verified"] * 16 + ["TU restart verified"]:
            raise ValueError("unexpected TU restart or exit sequence")
        check_copies(Path(env["OPENH2_RETAIL_ISO"]), Path(temp), "_jpn")
    print("Verified TU font selection, duplicate IDs, fallback and utility copies across restart")
    print("Verified TU game state startup, busy file and allocation recovery and shutdown")
    print("Verified TU voice memory and floating-point state across map modes")
    print("Verified TU animation cache pages and level reopen across map modes")
    print("Verified TU geometry cache pages, tag and level flush order across map modes")
    print("Verified TU worker shutdown and restart after rejection, startup, loop and disposal faults and propagated exception")


def check_tu_zlib(directory, objects):
    # These raw names must agree with the TU callers even before the entry unit links.
    providers = {"z_deflate": "zlib/deflate.c", "z_inflate": "zlib/inflate.c",
                 "blam_zlibVersion": "zlib/zutil.c", "blam_zError": "zlib/zutil.c"}
    files = {obj: path for obj, path in objects.items() if path in providers.values()}
    if set(files.values()) != set(providers.values()):
        raise ValueError("Missing TU zlib objects")
    defined, _, _ = read_symbols(directory, files)
    for name, path in providers.items():
        if defined.get(("_" if WINDOWS else "") + name) != {path}:
            raise ValueError(f"Missing TU definition of {name} in {path}")


def compile_game(directory, units, files, sdl, vulkan, verify_sep27, *, release=False, cache_dir=None):
    if verify_sep27 and (release or cache_dir is not None):
        raise ValueError("Release and cache options require TU 1.5")
    root = SOURCE if verify_sep27 else TU_SOURCE
    if verify_sep27:
        sep27_includes(directory)
    mode = ["-O2", "-DNDEBUG"] if release else ["-O1"]
    common = [*mode, "-msse2", "-DOPENH2_NATIVE", "-ftrivial-auto-var-init=zero",
              "-fno-color-diagnostics", "-I", PORT / "include"]
    game = [*common, "-D_XBOX", "-fms-extensions", "-fasm-blocks", "-fshort-wchar", "-ffunction-sections",
            "-fdata-sections", "-Wno-microsoft-enum-forward-reference", "-I", root]
    if not WINDOWS:
        game += ["-malign-double", "-mlong-double-64", "-fno-pic", "-fno-pie"]
    # Include the moved definitions before the game's own include directory.
    enums = [] if WINDOWS else enum_headers(directory / "enums", ENUMS, root)
    cpp = [*compiler(), *enums, *game, "-x", "c++", "-std=c++17", *xbox_cpp_flags()]
    if not verify_sep27:
        if not release:
            cpp += ["-DDEBUG", "-DASSERTS_ENABLED", "-DHK_DEBUG"]
        cpp.append("-DCOMPILING_ROCKALL_LIBRARY")
    if WINDOWS:
        # The UCRT header alone only declares integer abs overloads.
        cpp += ["-include", "cmath"]
    native = [*compiler(), *common, "-std=c++17", "-I", sdl / "include", "-I", vulkan / "include",
              "-I", PORT / "src", "-I", root]
    flags = {"cpp": cpp, "startup": [*cpp, "-I", directory, "-I", PORT / "src"],
             "storage": [*cpp, "-I", sdl / "include"],
             "c": [*compiler(), *game, "-x", "c", "-std=gnu89", "-Werror=implicit-function-declaration"],
             "native": native, "queue": [*native, "-I", directory, "-fms-extensions", "-fasm-blocks",
                                          *xbox_cpp_flags()]}
    # Read the host declarations before libtiff's compatibility header redefines const.
    flags["tiff"] = [*flags["c"], "-include", "stdio.h", "-include", "io.h"]
    if not WINDOWS:
        flags["tiff"] += ["-I", PORT / "include/linux"]
    if verify_sep27:
        # Compile file references and player storage for the same verification target.
        flags["queue"].append("-DOPENH2_VERIFY_SEP27")
        flags["storage"].append("-DOPENH2_VERIFY_SEP27")
        flags["saved_io"] = [*flags["startup"], "-DOPENH2_VERIFY_SEP27"]
        flags["storage_host"] = [*native, "-DOPENH2_VERIFY_SEP27"]
        check_abi(directory, flags)
    else:
        flags["async"] = [*cpp, "-I", sdl / "include", "-I", PORT / "src"]
        flags["zlib"] = [*flags["c"], "-DZ_PREFIX", "-DzlibVersion=blam_zlibVersion",
                         "-DzError=blam_zError", "-DDEF_MEM_LEVEL=8"]

    prefix, env = native_cache.configure(directory, cache_dir, cpp[0], release)

    def compile_one(job):
        i, path = job
        target = directory / f"u{i:04}.o"
        if path in units:
            source = root / path
            kind = "c" if path.endswith(".c") else "cpp"
            if path.startswith("libtiff/"):
                kind = "tiff"
            elif not verify_sep27 and path == "cseries/async.cpp":
                kind = "async"
            elif not verify_sep27 and units[path]["group"] == "zlib":
                kind = "zlib"
        else:
            source = PORT / path
            kind = {ASYNC: "queue", SHELL: "queue", INPUT: "queue", FILE_REFERENCES: "queue", FONT_FILES: "queue",
                    LANGUAGE: "queue", SOUND: "startup", UNICODE: "startup",
                    PLAYER_STORAGE: "storage", SAVED_IO: "startup",
                    PREINITIALIZE: "cpp", PRECISION: "cpp"}.get(path, "native")
            if verify_sep27 and path == SAVED_IO:
                kind = "saved_io"
            if verify_sep27 and path in (SIGNATURE, SHELL_STORAGE, "src/xbox/files.cpp"):
                kind = "storage_host"
        command = [*flags[kind], "-c", source, "-o", target]
        result = subprocess.run([*prefix, *command], env=env, capture_output=True, text=True, errors="replace")
        if prefix and result.returncode and "ccache: error:" in result.stderr:
            result = subprocess.run(command, capture_output=True, text=True, errors="replace")
        if result.returncode:
            if path not in units:
                raise RuntimeError(result.stderr[:1600])
            units[path]["blocked"] = diagnostic(result.stderr, root)
            return None
        check_machine(target)
        return target.name, path

    originals = sorted(path for path, unit in units.items() if "replacement" not in unit)
    with ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        objects = dict(item for item in pool.map(compile_one, enumerate(originals + files)) if item)
    if prefix and Path(env["CCACHE_STATSLOG"]).is_file():
        subprocess.run([*prefix, "--show-log-stats"], env=env, check=True)
    if not verify_sep27:
        check_tu_zlib(directory, objects)
        return objects, flags

    # Each full unit supersedes only its own partial definitions.
    definitions = cseries_definitions(objects.values())
    if definitions:
        objects[compile_cseries(directory, cpp, definitions)] = CSERIES_PARTIAL
    definitions = path_definitions(objects.values())
    if definitions:
        objects[compile_partial(directory, cpp, PATHS_PARTIAL, ['#include "tag_files/files.h"', *definitions])] = PATHS_PARTIAL
    if "saved_games/saved_game_files.cpp" not in objects.values():
        objects[compile_partial(directory, cpp, SAVED_FILES, saved_game_files())] = SAVED_FILES
    if "saved_games/playlist.cpp" not in objects.values():
        objects[compile_partial(directory, cpp, "generated/playlist.cpp", playlist_lifetime())] = "generated/playlist.cpp"
    if "game/players.cpp" not in objects.values():
        objects[compile_partial(directory, cpp, APPEARANCE, [
            '#include "game/players.h"', *functions("game/players.cpp", "player_appearance_initialize player_appearance_valid"),
        ])] = APPEARANCE
    return objects, flags


def link_command():
    options = (["-Wl,/subsystem:console,/largeaddressaware,/errorlimit:0,/demangle:no,/opt:ref"] if WINDOWS else
               ["-no-pie", "-Wl,--gc-sections,--no-demangle,--error-limit=0,-rpath,$ORIGIN"])
    return [*compiler(), "-fuse-ld=lld", *options, "-lbcrypt" if WINDOWS else "-lcrypto"]


def entry_lruv_cache(root):
    # Isolate cache lifetime from map loading and debug drawing.
    lruv = "memory/lruv_cache.cpp"
    extract = tu_section if root == TU_SOURCE else section
    definitions = [
        extract(lruv, "/* ---------- headers */", "bool lruv_lirp_enabled = true;"),
        *functions(lruv, "lruv_new lruv_allocation_size lruv_initialize lruv_reset_failed_pages "
                   "lruv_set_hole_algorithm lruv_delete", root=root),
    ]
    if root == TU_SOURCE:
        definitions.extend(["#ifdef DEBUG", *functions(lruv, "lruv_cache_verify", root=root), "#endif",
                            *functions(lruv, "lruv_block_get_age", root=root),
                            "#ifdef OPENH2_TEST_RESTART",
                            *functions(lruv, "lruv_resize lruv_flush lruv_block_delete lruv_get_page_count "
                                       "lruv_idle lruv_wrap_frame_index lruv_block_touched lruv_block_set_age "
                                       "lruv_block_get_address", root=root), "#endif"])
    return "\n".join([*definitions, "#undef THIS_FILE"])


def entry_font_cache(root):
    font = "text/font_cache.cpp"
    extract = tu_section if root == TU_SOURCE else section
    return "\n".join([
        entry_lruv_cache(root),
        extract(font, "/* ---------- headers */", "s_font_cache_globals font_cache_globals;"),
        *functions(font, "character_get font_cache_new font_cache_delete character_data_initialize "
                   "character_data_terminate font_character_hash_function font_character_compare_function "
                   "pixel_data_initialize pixel_data_terminate font_pixel_cache_delete_block_proc "
                   "font_pixel_cache_locked_block_proc", root=root),
        "#undef THIS_FILE",
    ])


def entry_cache():
    animation = "cache/xbox_animation_cache.cpp"
    return "\n".join([
        entry_font_cache(SOURCE),
        section(animation, "/* ---------- headers */", "static bool g_animation_cache_opened = false;"),
        *functions(animation, "animation_cache_new animation_cache_delete animation_cache_open animation_cache_count_incoming "
                   "animation_cache_locked_block_proc animation_cache_delete_block_proc wait_for_task_to_complete"),
    ])


def entry_sound_cache(root):
    cache = "cache/xbox_sound_cache.cpp"
    extract = tu_section if root == TU_SOURCE else section
    return "\n".join([
        extract(cache, "/* ---------- headers */", "static s_xbox_sound_cache_globals xbox_sound_cache_globals;"),
        *functions(cache, "sound_cache_new sound_cache_delete sound_cache_locked_block_proc "
                   "sound_cache_delete_block_proc", root=root),
        "#undef THIS_FILE",
    ])


def entry_sound():
    # Isolate the original startup calls from map loads, rendering and mixing.
    loops = "sound/looping_sound_manager.cpp"
    effects = "sound/sound_effect_manager.cpp"
    voices = "sound/sound_voice_manager.cpp"
    return "\n".join([
        entry_sound_cache(SOURCE),
        section(loops, "/* ---------- headers */", "bool can_play_details() const;\n};"),
        "s_data_array *g_looping_sound_data;",
        *functions(loops, "looping_sound_initialize looping_sound_dispose"),
        "#undef THIS_FILE",
        section(effects, "/* ---------- headers */", "s_sound_effect_definition const *sound_effect_definition;\n};"),
        "s_data_array *g_sound_effect_data;",
        *functions(effects, "sound_effect_manager_initialize sound_effect_manager_dispose"),
        "#undef THIS_FILE",
        section(voices, "/* ---------- headers */", "s_data_array *g_voice_data;"),
        *functions(voices, "sound_voice_manager_initialize sound_voice_manager_dispose"),
        *functions("math/random_math.cpp", "generate_random_seed"),
    ])


def entry_game_state():
    # Leave persistent storage and map callbacks out of the isolated shell link.
    state = "saved_games/game_state.cpp"
    xbox = "saved_games/game_state_xbox.cpp"
    return "\n".join([
        section(state, "/* ---------- headers */", "static s_game_state_globals game_state_globals;"),
        *functions(state, "game_state_initialize game_state_dispose game_state_malloc game_state_gpu_malloc "
                   "c_gamestate_allocation::ALLOCATE c_gamestate_allocation::DEALLOCATE game_state_restore_internal"),
        "#undef THIS_FILE",
        # Both files declare NUMBER_OF_SAVED_GAME_FILES in their private enums.
        section(xbox, "/* ---------- headers */", "enum\n{"),
        section(xbox, "k_game_state_temporary_storage_file_size =", "static s_xbox_game_state_globals xbox_game_state_globals;"),
        *functions(xbox, "game_state_allocate_buffer game_state_free_buffer game_state_create_or_open_file "
                   "game_state_close_file game_state_write_to_file game_state_file_is_valid game_state_yield_until_done "
                   "game_state_idle_save_game_block game_state_terminate_save_game_block"),
    ])


def playlist_lifetime():
    return functions("saved_games/playlist.cpp", "playlists_initialize playlists_dispose")


def entry_profiles():
    # COFF also resolves unrelated editor, random seed logging and variant paths.
    player = "saved_games/player_profile.cpp"
    variant = "saved_games/game_variant.cpp"
    return "\n".join([
        section(player, "/* ---------- headers */", "/* ---------- code */"),
        *functions(player, "player_profiles_initialize player_profiles_dispose player_profiles_enumerate_available_to_controller "
                   "player_profile_get player_profile_get_by_name player_profile_initialize_default "
                   "build_default_profile player_profile_read player_profile_fixup player_profile_new "
                   "player_profile_save_blocking player_profile_save_nonblocking player_profile_write"),
        "#undef THIS_FILE",
        '#include "saved_games/game_state.h"',
        section("math/random_math.cpp", "#define THIS_FILE", "static bool random_seed_debug_file_open;"),
        *functions("math/random_math.cpp", "random_math_initialize get_local_random_seed_address set_local_random_seed "
                   "get_local_random_seed"),
        '#include "saved_games/game_variant.h"',
        *playlist_lifetime(),
        section(variant, "struct s_game_variant_globals", "\n};"),
        "static s_game_variant_globals game_variant_globals;",
        *functions(variant, "game_variants_initialize game_variants_dispose"),
    ])


def check_entry(directory, objects, flags, sdl, library, runtime, test_vulkan):
    compiled = {path: obj for obj, path in objects.items()}
    paths = [ENTRY, "shell/shell.cpp", CSERIES_PARTIAL, "cseries/runtime_state.cpp", RUNTIME_STATE,
             PREFERENCES, SAVED_FILES, APPEARANCE, "cseries/sort.cpp",
             SEP27["replacements"]["memory/secure_signature.cpp"],
             "math/real_math.cpp", PERIODIC, "math/matrix_math.cpp",
             ASYNC, "cseries/async_task_buffer.cpp", ASYNC_HELPERS, FONT_GROUP, "tag_files/files.cpp",
             "memory/data.cpp", "memory/hashtable.cpp", "cache/cache_file_dynamic.cpp", "tag_files/tag_files.cpp",
             "memory/crc.cpp", *MANIFEST["files"], *STARTUP, "src/gpu/gpu_vulkan.cpp",
             "rasterizer/rasterizer_globals.cpp", GPU_INPUT, "input/input.cpp", "cache/physical_memory_map.cpp",
             "sound/sound_preferences.cpp", "src/audio/audio_output.cpp",
             "src/xbox/physical_memory.cpp", f"src/{TARGET}/physical_pages.cpp"]
    # Observe shutdown and host calls without changing the game link.
    cpp = [*flags["cpp"], "-Dcseries_dispose=host_cseries_dispose"]
    compiled[CSERIES_PARTIAL] = compile_cseries(directory, cpp, cseries_definitions(), "entry_cseries.cpp")
    # Keep the entry check independent of the game's partial units and
    # unrelated COFF dependencies on synchronous writes and the datastore.
    compiled["tag_files/files.cpp"] = compile_partial(directory, cpp, "entry_references.cpp", [
        '#include "tag_files/files.h"', *path_definitions(),
        *functions("tag_files/files.cpp", "file_reference_create file_reference_create_from_path "
                   "file_reference_copy file_reference_add_directory file_reference_set_name "
                   "file_reference_get_fullpath file_reference_get_name find_files"),
    ])
    for path, kind, names in [(ENTRY, "cpp", ["main"]),
                              (PLAYER_STORAGE, "storage", ["private_file_publish"]),
                              ("cache/physical_memory_map.cpp", "cpp", ["physical_memory_dispose"]),
                              (CODE_PAGES, "native", ["code_page_is_protected"]),
                              (PREFERENCES, "cpp", ["global_preferences_initialize"]),
                              (FONT_GROUP, "cpp", ["font_initialize", "font_dispose"]),
                              (SYSTEM_MEMORY, "native", ["system_malloc", "SDL_aligned_alloc", "SDL_aligned_free"]),
                              ("src/xbox/files.cpp", "storage_host", ["utility_preferences_open", "utility_file_resize", "ReadFile"]),
                              (PREINITIALIZE, "cpp", ["rasterizer_initialize", "rasterizer_is_initialized",
                                                      "rasterizer_dispose"]),
                              ("src/gpu/gpu_vulkan.cpp", "native", ["vulkan_preinitialize", "vulkan_window_new"]),
                              (INPUT, "queue", ["input_initialize", "input_dispose", "SDL_GetTicks"]),
                              (SOUND, "startup", ["sound_initialize", "sound_dispose"]),
                              (GPU_INPUT, "native", ["SDL_GetGamepads", "SDL_GetKeyboardFocus"]),
                              (RUNTIME_STATE, "native", ["SDL_aligned_alloc", "SDL_aligned_free"]),
                              (PERIODIC, "cpp", ["periodic_functions_initialize", "periodic_functions_dispose"]),
                              (ASYNC, "queue", ["async_initialize", "async_dispose", "async_task_change_priority",
                                                "SDL_CreateSemaphore", "SDL_WaitCondition"])]:
        compiled[path] = names[0] + ".o"
        # Runtime state and the caches have independent SDL allocation lifetimes.
        prefix = "cache" if path == SYSTEM_MEMORY else "host"
        defines = [f"-D{name}={prefix}_{name}" for name in names]
        source = (PORT if path.startswith("src/") else SOURCE) / path
        subprocess.run([*flags[kind], *defines, "-c", source, "-o", compiled[path]],
                       cwd=directory, check=True)
    exe = directory / ("entry.exe" if WINDOWS else "entry")
    (directory / "startup.inc").write_text("\n".join(functions("main/main.cpp", "main_startup_sequence")),
                                         encoding="utf-8")
    (directory / "entry_cache.inc").write_text(entry_cache(), encoding="utf-8")
    (directory / "entry_sound.inc").write_text(entry_sound(), encoding="utf-8")
    (directory / "entry_profiles.inc").write_text(entry_profiles(), encoding="utf-8")
    (directory / "entry_maps.inc").write_text("\n".join(cache_startup()), encoding="utf-8")
    (directory / "entry_game_state.inc").write_text(entry_game_state(), encoding="utf-8")
    test = [*flags["cpp"], "-I", PORT / "src", "-I", sdl / "include", "-I", directory]
    subprocess.run([*test, "-c", PORT / "tests/entry.cpp", "-o", "entry.o"], cwd=directory, check=True)
    subprocess.run([*test, "-c", PORT / "tests/entry_input.cpp", "-o", "entry_input.o"], cwd=directory, check=True)
    subprocess.run([*test, "-c", PORT / "tests/entry_sound.cpp", "-o", "entry_sound.o"], cwd=directory, check=True)
    subprocess.run([*test, "-c", PORT / "tests/entry_profiles.cpp", "-o", "entry_profiles.o"], cwd=directory, check=True)
    subprocess.run([*test, "-Dfont_cache_new=host_font_cache_new", "-Dfont_cache_delete=host_font_cache_delete",
                    "-Danimation_cache_new=host_animation_cache_new", "-Danimation_cache_delete=host_animation_cache_delete",
                    "-c", PORT / "tests/entry_cache.cpp",
                    "-o", "entry_cache.o"], cwd=directory, check=True)
    subprocess.run([*test, "-Dtag_files_open=host_tag_files_open", "-Dtag_files_close=host_tag_files_close",
                    "-c", PORT / "tests/tag_files.cpp", "-o", "entry_maps.o"], cwd=directory, check=True)
    subprocess.run([*test, "-Dgame_state_initialize=host_game_state_initialize",
                    "-Dgame_state_dispose=host_game_state_dispose", "-c", PORT / "tests/entry_game_state.cpp",
                    "-o", "entry_game_state.o"], cwd=directory, check=True)
    subprocess.run([*link_command(), *(compiled[path] for path in paths),
                    "entry.o", "entry_input.o", "entry_sound.o", "entry_profiles.o", "entry_cache.o", "entry_maps.o", "entry_game_state.o",
                    library, "-o", exe],
                   cwd=directory, check=True)
    check_image(exe, sys.platform)
    shutil.copyfile(runtime, directory / runtime.name)

    sys.path.insert(0, str(PORT / "tests"))
    from test_retail_inventory import SECTOR, fixture
    from font_files import check_fonts, font_image
    from game_state import check_game_state
    from tag_files import check_tag_files

    def run(env, *, command="", last="async_dispose", fault=None, diagnostic=None, vulkan=False,
            storage=None, image=None, restart=None):
        if fault:
            env = dict(env, OPENH2_TEST_SHELL_FAULT=fault)
        outcome = f"Halted in {fault}" if fault else f"Returned after {last}"
        video = "and Vulkan presentation" if vulkan else "after device failure"
        expected = [outcome]
        if "OPENH2_TEST_SAVE" in env or "OPENH2_TEST_WARM" in env:
            expected.insert(0, "Verified player storage")
        if fault != "runtime_state_allocate_buffer":
            expected.insert(0, f"Command line [{command}]")
        if restart is None:
            restart = fault is not None
        if restart:
            env = dict(env, OPENH2_TEST_RESTART="1")
            expected.append("Command line []")
            if "OPENH2_PLAYER_ROOT" in env:
                expected.append("Verified player storage")
            expected.append("Returned after async_dispose")
        expected.append(f"Verified sep27 entry {video}")
        with tempfile.TemporaryDirectory(dir=directory) as root:
            if not image:
                (Path(root) / "entry.iso").write_bytes(font_image())
            env = dict(env, OPENH2_RETAIL_ISO=str(image or "entry.iso"),
                       OPENH2_UTILITY_ROOT="" if "OPENH2_TEST_NO_UTILITY" in env else str(storage or root))
            if storage and (Path(storage) / "n-cache004.map").exists():
                env["OPENH2_TEST_MAP_WARM"] = "1"
            result = subprocess.run([exe], cwd=root, timeout=60, env=env, capture_output=True, text=True)
        actual = result.stdout.splitlines()
        if result.returncode or actual != expected:
            raise SystemExit(f"Entry check failed ({result.returncode}), expected {expected}\n"
                             f"{result.stdout}{result.stderr}")
        if diagnostic and diagnostic not in result.stderr:
            raise SystemExit(f"Missing shell diagnostic {diagnostic!r}\n{result.stderr}")
        if vulkan:
            print(result.stderr, end="")
        print(" | ".join(actual))

    env = dict(os.environ, SDL_PREFERRED_LOCALES="en", SDL_AUDIO_DRIVER="dummy")
    retail_image = env.pop("OPENH2_RETAIL_ISO", None)
    if retail_image:
        # Each entry runs in a different temporary directory.
        retail_image = Path(retail_image).resolve()
    env.pop("OPENH2_UTILITY_ROOT", None)
    for name in ("OPENH2_TEST_RESTART", "OPENH2_TEST_OCCUPIED_RANGE", "OPENH2_TEST_REJECT_CODE",
                 "OPENH2_LAUNCH_TITLE", "OPENH2_TEST_NO_UTILITY", "OPENH2_TEST_BAD_PROFILE_NAME", "OPENH2_PLAYER_ROOT",
                 "OPENH2_TEST_PROFILE_WRITES", "OPENH2_TEST_PROFILE_DASHBOARD", "OPENH2_TEST_DAMAGED_PROFILE",
                 "OPENH2_TEST_SEMAPHORE_FAILURE", "OPENH2_TEST_WARM", "OPENH2_TEST_SAVE", "OPENH2_TEST_READ_FAILURE",
                 "OPENH2_TEST_SHELL_FAULT", "OPENH2_TEST_SHELL_FAILURE", "OPENH2_TEST_FONT_WARM",
                 "OPENH2_TEST_FONT_SAVE", "OPENH2_TEST_FONT_FIXTURE", "OPENH2_TEST_FONT_READ",
                 "OPENH2_TEST_DAMAGED_MEDIA", "OPENH2_TEST_CACHE_FAILURE", "OPENH2_TEST_MAP_SLOTS",
                 "OPENH2_TEST_MAP_SAVE", "OPENH2_TEST_MAP_WARM", "OPENH2_TEST_ANIMATION_EVICTION",
                 "OPENH2_TEST_STATE_MEMORY", "OPENH2_TEST_STATE_REJECT", "OPENH2_TEST_STATE_WARM",
                 "OPENH2_TEST_STATE_WRITE", "OPENH2_TEST_STATE_RESIZE", "OPENH2_TEST_GAMEPADS",
                 "OPENH2_TEST_SOUND_MEMORY", "OPENH2_TEST_SOUND_PLATFORM_FAULT", "OPENH2_TEST_SOUND_SHARED_FAULT"):
        env.pop(name, None)
    rejected = subprocess.run([exe], cwd=directory, timeout=15, capture_output=True, text=True,
                              env=dict(env, OPENH2_TEST_REJECT_CODE="1", SDL_VIDEO_DRIVER="dummy"))
    if rejected.returncode != 1 or "could not verify read-only executable code" not in rejected.stderr:
        raise SystemExit(f"Expected code protection to stop startup: {rejected.stderr}")
    print("Verified early exit on rejected code mapping")
    dummy = dict(env, SDL_VIDEO_DRIVER="dummy")

    def reject_mount(storage, data, reason):
        image = storage / "entry.iso"
        image.write_bytes(data)
        result = subprocess.run([exe], cwd=storage, timeout=15, capture_output=True, text=True,
                                env=dict(dummy, OPENH2_RETAIL_ISO=str(image), OPENH2_UTILITY_ROOT=str(storage)))
        if result.returncode != 1 or reason not in result.stderr or result.stdout:
            raise ValueError(f"Expected mount rejection for {reason}: {result.stdout}{result.stderr}")

    with tempfile.TemporaryDirectory(dir=directory) as folder:
        storage = Path(folder)
        record = storage / "z-preferences.dat"
        key = storage / "preferences.key"
        run(dummy, storage=storage)
        defaults = record.read_bytes()
        if len(defaults) != 508 or defaults[20:24] != (8).to_bytes(4, "little"):
            raise ValueError("Expected the Shipping version 8 preference record")
        run(dict(dummy, OPENH2_TEST_SAVE="1"), storage=storage)
        saved = record.read_bytes()
        names = ("Absent", "dEfAuLt", "\u9810\u8a2d", "0123456789012345678901234567890")
        if saved[44:300] != b"".join(name.encode("utf-16le").ljust(64, b"\0") for name in names):
            raise ValueError("Expected four separate, terminated profile names")
        if saved == defaults or hmac.digest(key.read_bytes(), saved[20:], "sha256")[:20] != saved[:20]:
            raise ValueError("Expected authenticated native preference changes")
        run(dict(dummy, OPENH2_TEST_WARM="1"), storage=storage)
        if saved != record.read_bytes():
            raise ValueError("Warm startup changed the saved preferences")
        from player_profiles import check_custom_profiles
        check_custom_profiles(run, dummy, storage, key.read_bytes())
        # Keep the record valid so lookup sees the unterminated first slot.
        data = saved[20:44] + "A".encode("utf-16le") * 32 + saved[108:]
        malformed = hmac.digest(key.read_bytes(), data, "sha256")[:20] + data
        record.write_bytes(malformed)
        run(dict(dummy, OPENH2_TEST_WARM="1", OPENH2_TEST_BAD_PROFILE_NAME="1"), storage=storage,
            diagnostic="unterminated player profile name in preferences")
        if record.read_bytes() != malformed:
            raise ValueError("Profile lookup rewrote the preference record")
        print("Verified player storage, menu allocation failure, retry and bounded profile lookup")
        record.write_bytes(saved[:-1])
        run(dict(dummy, OPENH2_TEST_READ_FAILURE="1"), storage=storage,
            diagnostic="Cannot read z-preferences.dat")
        if record.read_bytes() != saved[:-1]:
            raise ValueError("Preferences were overwritten after a host read failure")
        old = (7).to_bytes(4, "little") + saved[24:]
        for damaged in (saved[:-1], bytes(20) + saved[20:], hmac.digest(key.read_bytes(), old, "sha256")[:20] + old):
            record.write_bytes(damaged)
            run(dummy, storage=storage)
            if record.read_bytes() != defaults:
                raise ValueError("Invalid preferences survived startup")
        oversized = bytes(509)
        record.write_bytes(oversized)
        reject_mount(storage, fixture(), "z-preferences.dat")
        if record.read_bytes() != oversized:
            raise ValueError("Oversized storage was overwritten")
        record.unlink()
        record.mkdir()
        reject_mount(storage, fixture(), "z-preferences.dat")
        record.rmdir()
        record.write_bytes(saved)
        key.unlink()
        reject_mount(storage, fixture(), "preferences key")
        if key.exists() or record.read_bytes() != saved:
            raise ValueError("Lost key must leave both preference paths untouched")
    print("Verified preference defaults, save, restart, short read, signature and version rejection")
    print("Verified preference preservation on storage, read and key failures")
    with tempfile.TemporaryDirectory(dir=directory) as folder:
        storage = Path(folder)
        for offset, reason in ((32 * SECTOR, "volume descriptor"), (35 * SECTOR + 0x208, "title certificate"),
                               (36 * SECTOR, "cache header")):
            data = fixture()
            data[offset] ^= 1
            reject_mount(storage, data, reason)
            if (storage / "cache.lock").exists():
                raise ValueError("Invalid DVD reached utility startup")
    print("Verified invalid DVD, title and map rejection before worker startup")
    check_fonts(run, directory, dummy, retail_image)
    check_tag_files(run, directory, dummy, retail_image)
    check_game_state(run, directory, dummy)
    for eviction in ("pending", "complete"):
        run(dict(dummy, OPENH2_TEST_ANIMATION_EVICTION=eviction))
    run(dict(dummy, OPENH2_TEST_NO_UTILITY="1"))
    demo = dict(dummy, OPENH2_LAUNCH_TITLE="XDEMOS")
    run(dict(dummy, OPENH2_TEST_OCCUPIED_RANGE="1"), diagnostic="could not reserve the cached address range")
    print("Verified occupied physical memory rejection, unmount and retry")
    run(demo, command="xdemo ", restart=True)
    run(dict(demo, OPENH2_TEST_SHELL_FAILURE="1"), command="xdemo ", last="rasterizer_is_initialized",
        diagnostic="Could not create the startup surface", restart=True)
    run(dummy, fault="input_initialize", diagnostic="Failed to enumerate test gamepads")
    pads = dict(dummy, OPENH2_TEST_GAMEPADS="1")
    run(pads)
    run(pads, fault="sound_initialize")
    run(pads, fault="sound_dispose")
    run(dict(pads, OPENH2_TEST_SOUND_MEMORY="1"), fault="sound_initialize")
    run(dict(pads, OPENH2_TEST_SOUND_PLATFORM_FAULT="1"), fault="sound_initialize",
        diagnostic="Test fault after opening sound output")
    run(dict(pads, OPENH2_TEST_SOUND_SHARED_FAULT="1"), fault="sound_initialize",
        diagnostic="Test fault with two sound references")
    run(dict(pads, SDL_AUDIO_DRIVER="invalid"), diagnostic="Sound output unavailable")
    print("Verified sound cache, playback controllers, channels, voices, output failure and disposal")
    run(pads, fault="input_dispose")
    print("Verified first input sample, four gamepads, enumeration failure, shutdown and restart")
    run(demo, command="xdemo ", fault="async_initialize", diagnostic="Mount the DVD before starting file I/O")
    run(dict(demo, OPENH2_TEST_SEMAPHORE_FAILURE="1"), command="xdemo ", fault="async_initialize",
        diagnostic="Failed to create test semaphore")
    for service in ("runtime_state_allocate_buffer", "periodic_functions_initialize",
                    "global_preferences_initialize", "font_initialize", "font_cache_new",
                    "tag_files_open", "animation_cache_new",
                    "game_state_initialize", "rasterizer_initialize", "rasterizer_is_initialized",
                    "main_loop", "game_state_dispose", "rasterizer_dispose",
                    "animation_cache_delete", "periodic_functions_dispose", "tag_files_close",
                    "font_dispose", "font_cache_delete", "async_dispose"):
        run(demo, command="xdemo ", fault=service)
    for index in range(1, 12):
        run(dict(dummy, OPENH2_TEST_CACHE_FAILURE=str(index)),
            fault="font_cache_new" if index <= 6 else "animation_cache_new" if index <= 9 else "sound_initialize")
    print("Verified same-process shell restart after normal exit, rejected startup and faults")
    print("Verified font, animation and sound caches, pending reads at disposal and recovery from 11 allocation failures")
    print("Verified secondary mount, runtime state, x87 precision, async I/O, host fault handling and title restart")
    if test_vulkan:
        run(env, vulkan=True, image=retail_image)
        run(env, vulkan=True, fault="main_loop")
        print("Verified persistent Vulkan presentation and restart after shutdown and a shell fault")


def link_game(directory, objects, library):
    exe = directory / ("openh2.exe" if WINDOWS else "openh2")
    command = [*link_command(), *objects, library, "-o", exe.name]
    result = subprocess.run(command, cwd=directory,
                            capture_output=True, text=True, errors="replace")
    if result.returncode == 0:
        check_image(exe, sys.platform)
    errors = []
    unresolved = set()
    for line in result.stderr.splitlines():
        if ": error: undefined symbol: " in line:
            unresolved.add(line.split(": error: undefined symbol: ", 1)[1])
        elif "error:" in line and "linker command failed with exit code" not in line:
            errors.append(line)
    if result.returncode not in (0, 1) or (result.returncode and not errors and not unresolved):
        raise RuntimeError(result.stderr[:1000])
    return exe, dict(command=command,
                     status="failed" if result.returncode else "linked", errors=errors,
                     unresolved=sorted(unresolved), diagnostics=result.stderr.splitlines())


def check_sep27_providers(defined):
    for windows, linux, owner in (
            ("?saved_game_files_initialize@@YAXXZ", "_Z27saved_game_files_initializev", SAVED_FILES),
            ("?saved_game_file_read_blocking@@YA_NJPAXJ@Z", "_Z29saved_game_file_read_blockinglPvl", SAVED_FILES),
            ("?saved_game_file_write_blocking@@YA_NJPB_WPAXJ@Z", "_Z30saved_game_file_write_blockinglPKwPvl", SAVED_FILES),
            ("?saved_game_file_write_nonblocking@@YA_NJPB_WPAXJPAUs_saved_game_io_completion@@@Z",
             "_Z33saved_game_file_write_nonblockinglPKwPvlP26s_saved_game_io_completion", SAVED_FILES),
            ("?player_profile_new@@YAJW4e_controller_index@@QA_W@Z",
             "_Z18player_profile_new18e_controller_indexPw", "saved_games/player_profile.cpp"),
            ("?player_profile_get_by_name@@YA_NPB_WPAUs_player_profile@@PAJ@Z",
             "_Z26player_profile_get_by_namePKwP16s_player_profilePl", "saved_games/player_profile.cpp"),
            ("?sound_initialize@@YAXXZ", "_Z16sound_initializev", SOUND),
            ("?sound_dispose@@YAXXZ", "_Z13sound_disposev", SOUND),
            ("?input_initialize@@YA_NXZ", "_Z16input_initializev", INPUT),
            ("?input_dispose@@YAXXZ", "_Z13input_disposev", INPUT),
            ("?gpu_input_dispose@@YAXXZ", "_Z17gpu_input_disposev", GPU_INPUT)):
        symbol = windows if WINDOWS else linux
        if defined.get(symbol) != {owner}:
            raise ValueError(f"Expected {symbol} from {owner}, got {defined.get(symbol)}")


def link_evidence(directory, objects, units, link, verify_sep27):
    defined, required, labels = read_symbols(directory, objects)
    if link["status"] != "blocked" and defined.get("_main" if WINDOWS else "main") != {ENTRY}:
        raise ValueError(f"Missing or ambiguous game entry: {units[ENTRY]}")
    candidates = source_index(units, SOURCE if verify_sep27 else TU_SOURCE)
    phases = {}
    if verify_sep27:
        check_sep27_providers(defined)
        phases, systems, memory = roots()
    evidence = {}
    for symbol in link["unresolved"]:
        label = labels.get(symbol, symbol)
        name = function_name(label)
        callers = sorted(required.get(symbol, ()))
        providers = sorted(candidates.get(name, ()))
        evidence[symbol] = dict(label=label, callers=callers, candidates=providers,
                                stages=[k for k, names in phases.items() if name in names],
                                owners=sorted({p.split("/")[0] for p in providers or callers}))
    link["unresolved"] = evidence
    if not verify_sep27:
        return {}
    return dict(systems=systems, map_memory=memory,
                generated={p: u["blocked"]["header"] for p, u in units.items()
                           if (u.get("blocked", {}).get("header") or "").startswith("generated/")})


def blocked_paths(report):
    return {p for p, unit in report["units"].items() if "blocked" in unit}


def check_regressions(report):
    # Never trade one previously working unit for an unrelated recovery.
    tu = report.get("configuration") == "tu15_debug"
    name = "tu_game_blockers.txt" if tu else "game_blockers.txt"
    baseline = (PORT / "tests" / name).read_text(encoding="utf-8")
    known = {path for target, path in (line.split() for line in baseline.splitlines())
             if target in ("both", TARGET)}
    unexpected = blocked_paths(report) - known
    if unexpected:
        raise SystemExit(f"New native compilation failures: {sorted(unexpected)}")
    if tu:
        gaps = (PORT / "tests/tu_entry_gaps.txt").read_text(encoding="utf-8")
        known_symbols = {symbol for target, symbol in (line.split() for line in gaps.splitlines()) if target == TARGET}
    else:
        known_symbols = ENTRY_GAPS[TARGET]
    missing = [key for key, item in report["link"]["unresolved"].items()
               if ENTRY in item["callers"] and key not in known_symbols]
    if missing:
        raise SystemExit(f"New unresolved entry references: {missing}")


def changes(before, after):
    if before.get("configuration") != after["configuration"] or before["units"].keys() != after["units"].keys():
        raise ValueError("Expected the same Xbox configuration and source list")
    if any(before[key] != after[key] for key in ("target", "compiler", "linker", "stdlib", "flags", "schema")):
        raise ValueError("Expected a report from the same target and toolchain with identical flags")

    def difference(old, new):
        return dict(new=sorted(new - old), resolved=sorted(old - new), remaining=sorted(new & old))

    unresolved = None
    if all(link["status"] in ("failed", "linked") and not link["errors"] for link in (before["link"], after["link"])):
        unresolved = difference(set(before["link"]["unresolved"]), set(after["link"]["unresolved"]))
    return dict(revision=before["revision"], blocked=difference(blocked_paths(before), blocked_paths(after)),
                unresolved=unresolved)


def version(command):
    return subprocess.check_output([*command, "--version"], text=True).splitlines()[0]


def standard_library():
    macros = subprocess.check_output([*compiler(), "-std=c++17", "-x", "c++", "-E", "-dM", "-"],
                                     input="#include <new>\n", text=True)
    for line in macros.splitlines():
        if line.startswith(("#define _MSVC_STL_UPDATE ", "#define __GLIBCXX__ ", "#define _LIBCPP_VERSION ")):
            return line.removeprefix("#define ")
    raise ValueError("Unknown standard library")


def accept_build(report, report_only):
    link = report["link"]
    blocked = blocked_paths(report)
    if link["errors"] or link["status"] == "blocked":
        raise SystemExit("Unexpected game build failure")
    if "changes" in report and report["changes"]["blocked"]["new"]:
        raise SystemExit("Previously compiled units are blocked")
    if report_only:
        return False
    if report.get("configuration") != "tu15_debug":
        raise SystemExit("Only TU 1.5 Debug can be installed as the game")
    if blocked or link["status"] != "linked":
        raise SystemExit("Incomplete game")
    return True


def check_release_callers(debug_blocked, sdl, vulkan, library, runtime, cache_dir=None):
    # Keep the Debug link inventory and its entry requirements independent.
    units, files = tu_inputs()
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        objects, flags = compile_game(directory, units, files, sdl, vulkan, False, release=True, cache_dir=cache_dir)
        blocked = {path for path, unit in units.items() if "blocked" in unit}
        extra = blocked - debug_blocked
        known = {"ai/ai_debug.cpp", "game/multiplayer_game_hopper_file.cpp",
                 "networking/online/online_message_of_the_day.cpp"}
        print(f"TU Release {TARGET} x86: {len(units) - len(blocked)} compiled, {len(blocked)} blocked")
        print("Additional Release blockers:", sorted(extra))
        if extra - known:
            raise SystemExit(f"New Release compilation failures: {sorted(extra - known)}")
        _, link = link_game(directory, objects, library)
        print("TU Release link:", link["status"], len(link["unresolved"]), "unresolved")
        if link["errors"]:
            raise SystemExit(f"Unexpected Release link errors: {link['errors'][:4]}")
        print("Isolated callers only. The read-only page assertion is Debug only.")
        check_tu_callers(directory, objects, flags, sdl, library, runtime)


def build_game(report_only, previous, test_vulkan=False, *, verify_sep27=False, check_release=False,
               cache_dir=None):
    if cache_dir is not None and (verify_sep27 or not report_only):
        raise ValueError("Local cache requires a TU inventory")
    if check_release and (verify_sep27 or not report_only):
        raise ValueError("Release checks require a TU inventory")
    if verify_sep27:
        if not report_only:
            raise SystemExit("Only TU 1.5 Debug can be installed as the game")
        units, host = inputs()
        files = select_sources(units, host)
        configuration = CONFIGURATION
        destination = OUTPUT / "sep27-verification.json"
    else:
        units, files = tu_inputs()
        configuration = "tu15_debug"
        destination = OUTPUT / "native-game.json"
    before = json.loads(previous.read_text(encoding="utf-8")) if previous else None
    sdl, vulkan, library, runtime = make(OUTPUT)
    check_image(runtime, sys.platform)
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        objects, flags = compile_game(directory, units, files, sdl, vulkan, verify_sep27, cache_dir=cache_dir)
        if "blocked" in units[ENTRY]:
            link = dict(status="blocked", errors=[], unresolved=[], diagnostics=[])
        else:
            exe, link = link_game(directory, objects, library)
        blocked = {p: u["blocked"] for p, u in units.items() if "blocked" in u}
        compiled = sum(path in units for path in objects.values())
        replaced = sum("replacement" in unit for unit in units.values())
        if not compiled or compiled + replaced + len(blocked) != len(units):
            raise ValueError("Incomplete native compilation inventory")
        print(f"{configuration} {TARGET} x86: {compiled} compiled, {replaced} replaced, "
              f"{len(blocked)} blocked, {len(files)} port units")
        if CSERIES_PARTIAL in objects.values():
            print(f"Partial units in {CSERIES_PARTIAL}:", [p for p in CSERIES_FUNCTIONS if p in blocked])
        if link["status"] == "blocked":
            print(f"Link blocked before LLD by {ENTRY}:", blocked[ENTRY]["reason"])
        else:
            print("Link:", link["status"], len(link["unresolved"]), "unresolved", link["errors"][:4])
        extra = link_evidence(directory, objects, units, link, verify_sep27)
        causes = Counter(b["header"] or b["reason"] for b in blocked.values())
        print("First failures:", causes.most_common(12))
        report = dict(schema=1, configuration=configuration, target=TARGET + "-x86", revision=subprocess.check_output(
                          ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                      compiler=version(compiler()), stdlib=standard_library(),
                      linker=version(["lld-link" if WINDOWS else "ld.lld"]),
                      flags=flags, entry=ENTRY, units=units, objects=objects, causes=causes, link=link,
                      indirect=extra, runtime="untested")
        # Keep local build paths out of hosted reports and stable across runs.
        data = json.dumps(report, default=lambda path: path.as_posix())
        for path, label in ((directory, "<temp>"), (ROOT, ".")):
            data = data.replace(path.as_posix(), label).replace(json.dumps(str(path))[1:-1], label)
        report = json.loads(data)
        if before is not None:
            report["changes"] = changes(before, report)
        destination.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(destination)
        if report_only:
            check_regressions(report)
        if verify_sep27:
            check_entry(directory, objects, flags, sdl, library, runtime, test_vulkan)
        else:
            check_tu_callers(directory, objects, flags, sdl, library, runtime)
        if not accept_build(report, report_only):
            if check_release:
                check_release_callers(set(blocked), sdl, vulkan, library, runtime, cache_dir)
            print("Inventory only. No game executable installed.")
            return
        shutil.copyfile(runtime, OUTPUT / runtime.name)
        shutil.copy2(exe, OUTPUT / exe.name)
