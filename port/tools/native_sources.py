"""Source selection shared by the desktop host, TU callers and sep27 verification checks."""

import json
import re
from pathlib import Path

from check_x86 import sep27_section as section, tu_section


PORT = Path(__file__).resolve().parents[1]
SOURCE = PORT.parent / "versions/02.09.27.09809/source"
TU_SOURCE = PORT.parent / "versions/02.09.27.09809_TU1.5/source"
MANIFEST = json.loads((PORT / "port.json").read_text(encoding="utf-8"))
HOST = MANIFEST["host"] + MANIFEST["files"]
ASYNC = MANIFEST["sep27_verification"]["replacements"]["cseries/async.cpp"]
ASYNC_HELPERS = "cseries/async_helpers.cpp"


def functions(path, names, *, root=SOURCE):
    """Select complete, unmodified definitions with column-zero braces."""
    text = (root / path).read_text(encoding="utf-8")
    if root == SOURCE and path == "cache/cache_files_windows.cpp":
        # The tag tools define their own readers after the Xbox implementation.
        text = text.replace(section(path, "#ifdef TAG_BUILD", "#endif // TAG_BUILD"), "")
    for name in names.split():
        pattern = rf"^(?:static __declspec\(noinline\) )?[\w *:]*\b{re.escape(name)}\([^\n]*\)(?: const)?\n\{{\n.*?^\}}"
        matches = re.findall(pattern, text, re.M | re.S)
        if len(matches) != 1:
            raise ValueError(f"Expected one definition of {name} in {path}")
        yield matches[0]


def file_paths():
    source = "tag_files/files_windows.cpp"
    return [
        section(source, "enum\n{\n\tDIRECTORY_SEPARATOR", "\n};"),
        *functions(source, "string_is_absolute_path file_location_get_full_path file_path_add_name "
                   "file_path_remove_name file_path_add_extension file_path_split"),
    ]


def cache_startup():
    """Shared sep27 definitions for the isolated file and shell checks."""
    cache = "cache/cache_files.cpp"
    maps = "cache/cache_files_windows.cpp"
    return [
        section(cache, "enum\n{\n\tk_cache_file_structure_bsp_header_signature", "\n};"),
        section(cache, "char const *k_multiplayer_shared_scenario_tag =", 'char const *k_cache_file_extension = ".map";'),
        *functions(cache, "cache_file_header_verify tag_files_open tag_files_close"),
        section(maps, "#define THIS_FILE", "\n};"),
        section(maps, "#define PRIMARY_UTILITY_DRIVE_ROOT", "static s_cache_file_copy_globals cache_file_copy_globals;"),
        *map_startup_functions(SOURCE),
    ]


def map_startup_functions(root):
    maps = "cache/cache_files_windows.cpp"
    return functions(maps, "cache_files_initialize cache_files_dispose cache_files_delete_if_language_has_changed "
                     "cache_files_delete_if_build_number_has_changed cache_files_delete_all cached_map_files_delete "
                     "cached_map_files_open_all cached_map_file_get_shared cached_map_file_get cached_map_file_get_handle "
                     "copy_and_strip_suffix canonicalize_map_path cache_file_get_maximum_size cache_file_read_header_from_dvd "
                     "cache_map_file_is_loaded cached_map_file_get_size find_map_file_table_entry cached_map_file_get_shared_index "
                     "cached_map_file_get_path_explicit_drive cached_map_file_get_path cached_map_file_read_header", root=root)


def input_startup():
    source = "input/input_xbox.cpp"
    # Shipping ends the globals before Profile's debug keyboard fields.
    return "\n".join([
        section(source, "enum\n{\n\tNUMBER_OF_VIRTUAL_CODES", "\n};"),
        section(source, "struct rumble_state", "long memory_units_last_change_time;") + "\n};",
        "static s_input_globals input_globals;",
        *functions(source, "input_has_gamepad input_get_gamepad_state input_get_gamepad_type "
                   "input_gamepad_has_memory_unit input_get_memory_units_last_change_time "
                   "input_suppress update_threshold"),
    ])


def sound_startup():
    # Both full units still include Xbox DirectSound types.
    manager = "sound/sound_manager.cpp"
    playback = "sound/sound_playback_controller.cpp"
    return "\n".join([
        section(manager, "static long g_sound_manager_reference_count", "s_sound_manager_globals *g_sound_manager_globals = NULL;"),
        *functions(manager, "channel_get sound_initialize sound_dispose sound_is_active sound_manager_get_flip_flop"),
        section(playback, "s_data_array *g_sound_playback_controller_data =", "c_sound_playback_controller *g_default_playback_controller = NULL;"),
        *functions(playback, "c_sound_playback_controller::initialize sound_playback_controllers_initialize "
                   "sound_playback_controllers_dispose"),
    ])


def saved_game_files():
    """Use the native U: drive without the Xbox dashboard image."""
    source = "saved_games/saved_game_files.cpp"
    return [
        section(source, "/* ---------- headers */", "#include <new>"),
        '#include "xbox/saved_games.h"',
        'using namespace xbox;',
        section(source, "#define THIS_FILE", "long m_enumerated_index;\n};"),
        section(source, "/* ---------- prototypes */",
                "get_hardcoded_default_player_profile_name_string(e_language language);"),
        section(source, "inline ENUM_POSTFIX_INCREMENT(e_memory_unit)",
                "s_saved_game_files_globals g_saved_game_files_globals = { 0 };"),
        "static_assert(sizeof(s_saved_game_files_main_menu_globals) == 0x6BF00);",
        "static_assert(sizeof(s_enumerated_saved_game_file) == 0x40);",
        *functions(source, "saved_game_files_initialize saved_game_files_initialize_for_new_map "
                   "saved_game_files_dispose_from_old_map saved_game_files_dispose wait_for_async_io_completion "
                   "saved_game_files_initialize_from_main_menu saved_game_files_memory_initialize "
                   "saved_game_files_memory_dispose saved_game_files_memory_initialize_internal "
                   "saved_game_files_memory_dispose_internal saved_game_files_enumerate_available_to_controller "
                   "saved_game_file_get_display_name saved_game_file_read_blocking saved_game_file_read_nonblocking "
                   "saved_game_index_compare saved_game_files_build_ascii_memory_unit_pathname "
                   "find_and_create_directory_if_necessary enumerate_default_player_profiles "
                   "saved_game_files_update saved_game_files_make_up_to_date memory_unit_has_changed "
                   "enumerate_memory_unit parse_full_saved_game_display_name "
                   "get_cached_saved_game_file_entry build_saved_game_file_index saved_game_file_get_file_name "
                   "saved_game_file_get_display_id saved_game_is_default_from_saved_game_file_index "
                   "enumerated_index_from_saved_game_file_index memory_unit_from_saved_game_file_index "
                   "type_from_saved_game_file_index salt_from_saved_game_file_index saved_game_files_get_last_error "
                   "saved_game_files_reset_last_error saved_game_files_set_last_error get_saved_game_full_path "
                   "saved_game_file_name_unique create_enumerated_saved_game_file delete_enumerated_saved_game_file "
                   "append_cached_saved_game_file_entry remove_cached_saved_game_file_entry count_enumerated_profiles_in_mapfile "
                   "saved_game_files_get_certifiable_total_saved_game_files_count get_saved_game_full_display_name "
                   "saved_game_file_size saved_game_files_compute_storage_block_count saved_game_files_compute_storage_block_count_direct "
                   "saved_game_files_sufficient_storage_block_available must_synchronize_metadata_display_name_with_name "
                   "saved_game_file_write_blocking saved_game_file_write_nonblocking"),
        section(source, "c_saved_game_file_initializer::c_saved_game_file_initializer", "return result;\n}"),
        section(source, "c_saved_game_file_enumerator::c_saved_game_file_enumerator", "return found;\n}"),
        *functions(source, "string_list_get_hardcoded_normal_string_by_language "
                   "get_hardcoded_player_profile_display_name_string get_hardcoded_slayer_display_name_string "
                   "get_hardcoded_koth_display_name_string get_hardcoded_race_display_name_string "
                   "get_hardcoded_oddball_display_name_string get_hardcoded_juggernaut_display_name_string "
                   "get_hardcoded_headhunter_display_name_string get_hardcoded_ctf_display_name_string "
                   "get_hardcoded_assault_display_name_string get_hardcoded_territories_display_name_string "
                   "get_hardcoded_playlist_display_name_string get_hardcoded_default_player_profile_name_string"),
    ]


def saved_game_io(*, tu=False):
    root, select = (TU_SOURCE, tu_section) if tu else (SOURCE, section)
    source = "saved_games/saved_game_files_async_windows.cpp"
    return "\n".join([
        *functions("saved_games/saved_game_files.cpp", "get_hardcoded_player_profile_display_name_string", root=root),
        select(source, "#define THIS_FILE", "\n") if tu else
        select(source, "#ifdef _XBOX\n#define NON_ROAMABLE_TITLE_DATA_PATH", "#endif"),
        select(source, "struct s_saved_game_read_context", "\n};"),
        select(source, "struct s_saved_game_write_context", "\n};"),
        select(source, "static e_async_completion saved_game_read_async_callback(", ");"),
        select(source, "static e_async_completion saved_game_write_async_callback(", ");"),
        select(source, "c_saved_game_metadata_updater::c_saved_game_metadata_updater(long saved_game_file_index, "
                "s_enumerated_saved_game_file const *original_save_file) :", "\n}"),
        *functions(source, "get_metadata_updater_pointer c_saved_game_metadata_updater::get_full_file_path "
                   "saved_game_async_queue_write saved_game_write_async_callback", root=root),
        *functions(source, "saved_game_async_queue_read saved_game_read_async_callback", root=root),
    ])


def unicode_strings():
    return "\n".join(functions("text/unicode.cpp", "ustrnlen ustrnzcpy ustrnzcat"))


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
