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
