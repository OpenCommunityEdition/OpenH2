#ifndef __VIRTUAL_KEYBOARD_H__
#define __VIRTUAL_KEYBOARD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "saved_games/saved_game_files.h"

/* ---------- constants */

enum e_virtual_keyboard_context
{
	_context_none = NONE,
	_context_new_player_profile_name = 0,
	_context_new_player_profile_name_from_start_screen,
	_context_new_player_profile_name_from_controller_sign_in,
	_context_new_player_profile_name_from_solo_campaign_start,
	_context_edit_player_profile_name,
	_context_new_variant_name,
	_context_edit_variant_name,
	_context_rename_default_variant_name,
	_context_new_playlist_name,
	_context_edit_playlist_name,
	_context_new_saved_film_name,
	_context_edit_saved_film_name,
	_context_text_message,
	_context_name_network_squad,
	_context_dot_command,
	_context_text_chat_message, /* the lobby's; this name and the next are ours */
	_context_search_description,
	k_context_count,

	/* so that screen_filter_select.cpp compiles until it uses the new name */
	_context_new_clan_name = _context_search_description
};

/* ---------- prototypes */

void virtual_keyboard_invoke(
	e_controller_index controller_index,
	e_virtual_keyboard_context context,
	wchar_t *buffer,
	short buffer_length);
void virtual_keyboard_invoke_for_variant_name(
	e_controller_index controller_index,
	e_virtual_keyboard_context context,
	e_saved_game_file_type variant_type,
	wchar_t *buffer,
	short buffer_length);
bool virtual_keyboard_active(void);

#endif // __VIRTUAL_KEYBOARD_H__
