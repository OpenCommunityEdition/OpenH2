#ifndef __EDITOR_WINDOWS_H__
#define __EDITOR_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"

/* ---------- prototypes */

bool editor_process_keys(bool process_keys);
bool editor_has_focus(void);
HWND editor_get_main_status_bar(void);
void editor_set_main_status_bar(HWND hwnd);
bool editor_is_key_down(int virtual_key);
void editor_set_game_focus(void);
void editor_release_game_focus(void);
LRESULT CALLBACK MainWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

#endif // __EDITOR_WINDOWS_H__
