"""Source selection shared by the desktop host, game and isolated caller checks."""

import json
import re
from pathlib import Path

from check_x86 import sep27_section as section


PORT = Path(__file__).resolve().parents[1]
SOURCE = PORT.parent / "versions/02.09.27.09809/source"
MANIFEST = json.loads((PORT / "port.json").read_text(encoding="utf-8"))
HOST = MANIFEST["host"] + MANIFEST["files"]
ASYNC = MANIFEST["game"]["replacements"]["cseries/async.cpp"]
ASYNC_HELPERS = "cseries/async_helpers.cpp"


def functions(path, names):
    """Select complete, unmodified definitions with sep27's column-zero braces."""
    text = (SOURCE / path).read_text(encoding="utf-8")
    for name in names.split():
        pattern = rf"^[\w *:]*\b{re.escape(name)}\([^\n]*\)(?: const)?\n\{{\n.*?^\}}"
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
        section(maps, "#define THIS_FILE", "static s_cache_file_copy_globals cache_file_copy_globals;"),
        *functions(maps, "cache_files_initialize cache_files_dispose cache_files_delete_if_language_has_changed "
                   "cache_files_delete_if_build_number_has_changed cache_files_delete_all cached_map_files_delete "
                   "cached_map_files_open_all cached_map_file_get_shared cached_map_file_get cached_map_file_get_handle "
                   "copy_and_strip_suffix canonicalize_map_path cache_file_get_maximum_size cache_file_read_header_from_dvd "
                   "cache_map_file_is_loaded cached_map_file_get_size find_map_file_table_entry cached_map_file_get_shared_index "
                   "cached_map_file_get_path_explicit_drive cached_map_file_get_path cached_map_file_read_header"),
    ]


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
