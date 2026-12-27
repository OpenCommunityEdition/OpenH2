#ifndef __SAPIEN_UI_EXTENSIONS_H__
#define __SAPIEN_UI_EXTENSIONS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- prototypes */

/* The window with the bar while a scenario is loaded or saved. The menu of the main window is off until it is hidden. */
void sapien_progress_show(void);
void sapien_progress_set_text(CString text);
void sapien_progress_set_range(int lower, int upper);
void sapien_progress_set_position(int position);
void sapien_progress_hide(void);

CString sapien_get_window_title(CString scenario_path);

void sapien_ui_extensions_new_element(tag_block_definition const *definition, tag_block *block, long index);

#endif // __SAPIEN_UI_EXTENSIONS_H__
