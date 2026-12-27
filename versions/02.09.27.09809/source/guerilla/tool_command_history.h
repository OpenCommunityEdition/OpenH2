#ifndef __TOOL_COMMAND_HISTORY_H__
#define __TOOL_COMMAND_HISTORY_H__
#pragma once

/* ---------- headers */

#include "tool/import_class.h"

/* ---------- types */

class structured_resource_node;

/* ---------- prototypes */

long tool_command_history_get_count();
import_class const* tool_command_history_get_class(long mru_index);
void tool_command_history_get_arguments(long mru_index, CStringArray* arguments);
void tool_command_history_set_last_used(CString verb, CStringArray const& arguments);
void tool_command_history_save(structured_resource_node& node);
void tool_command_history_load(structured_resource_node const& node);

#endif // __TOOL_COMMAND_HISTORY_H__
