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


def async_file_operations():
    # The queue compares the actual read callback address when priorities tie.
    return "\n".join([
        section(ASYNC_HELPERS, "struct s_create_file_task\n{", "\n};"),
        section(ASYNC_HELPERS, "struct s_write_position_task\n{", "\n};"),
        section(ASYNC_HELPERS, "struct s_set_file_size_task\n{", "\n};"),
        section(ASYNC_HELPERS, "struct s_async_flush_file_task\n{", "\n};"),
        section(ASYNC_HELPERS, "unsigned long k_maximum_async_write_size =", ";"),
        section(ASYNC_HELPERS, "struct s_read_position_task\n{", "\n};"),
        section(ASYNC_HELPERS, "unsigned long k_maximum_async_read_size =", ";"),
        *functions(ASYNC_HELPERS, "set_file_position report_io_error async_read_position_callback "
                   "verify_writeable_memory async_read_position async_compare_tasks_start async_compare_tasks"),
        *functions(ASYNC_HELPERS, "async_create_file_callback async_create_file async_write_position_callback "
                   "async_write_position_ex set_file_size_callback async_set_file_size "
                   "async_flush_file_callback async_flush_file async_flush_file_blocking"),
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
