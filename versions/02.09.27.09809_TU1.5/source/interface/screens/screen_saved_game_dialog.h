#ifndef __SCREEN_SAVED_GAME_DIALOG_H__
#define __SCREEN_SAVED_GAME_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

typedef void (*t_saved_game_dialog_done_callback)(unsigned long context_data);

/* ---------- prototypes */

void display_save_game_dialog(
	e_window_index window_index,
	short controller_mask,
	string_id title,
	t_saved_game_dialog_update_callback update_callback,
	t_saved_game_dialog_done_callback done_callback,
	unsigned long context_data);

#endif // __SCREEN_SAVED_GAME_DIALOG_H__
