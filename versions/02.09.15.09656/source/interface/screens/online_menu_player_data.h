#ifndef __ONLINE_MENU_PLAYER_DATA_H__
#define __ONLINE_MENU_PLAYER_DATA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_online_menu_display_name_buffer_length = 48,
	k_online_menu_state_data_size = 4
};

/* ---------- types */

struct s_online_menu_friend_datum : s_datum_header
{
	short list_index;
	s_xuid xuid;
	char gamertag[XONLINE_GAMERTAG_SIZE];
	dword presence_flags;
	s_transport_secure_identifier session_id;
	dword title_id;
	s_xuid clan_xuid;
	wchar_t display_name[k_online_menu_display_name_buffer_length];
	byte state_data_size;
	byte state_data[k_online_menu_state_data_size];
};

struct s_online_menu_clan_member_datum : s_online_menu_friend_datum
{
	e_game_clan_privilege_level privilege_level;
	dword member_flags;
};

/* ---------- inline code */

inline s_xuid const *online_friend_get_xuid(_XONLINE_FRIEND const *online_friend)
{
	s_xuid const *result = NULL;
	if (online_friend != NULL)
	{
		result = &online_friend->xuid;
	}
	return result;
}

inline char const *online_friend_get_gamertag(_XONLINE_FRIEND const *online_friend)
{
	char const *result = "";
	if (online_friend != NULL)
	{
		result = online_friend->szGamertag;
	}
	return result;
}

/* ---------- prototypes */

void online_menu_clear_driver_clan_data();
void online_menu_clan_member_privilege_level_to_string(e_game_clan_privilege_level privilege_level, c_static_wchar_string<256> *out_string);
void online_menu_force_data_refresh();
void online_menu_friend_datum_to_online_friend(s_online_menu_friend_datum const *datum, _XONLINE_FRIEND *out_friend);
bool online_menu_get_clan(s_online_clan *clan);
bool online_user_has_clan(s_xuid const *player_xuid, s_xuid *clan_xuid, wchar_t clan_name[k_maximum_clan_name_length]);
bool online_user_is_in_friends_list(s_xuid const *xuid);
bool online_user_is_in_clan_list(s_xuid const *xuid);
bool online_menu_is_last_overlord_in_clan(e_controller_index controller, s_xuid const *clan_xuid);
void online_menu_initialize_friends_and_clan_data(e_controller_index controller);
void online_menu_dispose_friends_and_clan_data();
void online_menu_update_friends_and_clan_data();
bool online_menu_friends_list_enumerated();
bool online_menu_clan_list_enumerated();
s_data_array *online_menu_get_clan_data();
s_data_array *online_menu_get_clan_display_order();
s_data_array *online_menu_get_friends_data();
void online_user_get_useful_presence_info(s_xuid const *xuid, bool *is_friend, bool *is_clanmate, dword *presence_flags, dword *title_id, bool *session_id_valid, _XONLINE_FRIEND *out_friend);
bool online_menu_get_driver_clan_member_data(s_clan_member *member);
void online_user_get_title_name_from_title_id(dword title_id, wchar_t *title_name, long title_name_length);

#endif // __ONLINE_MENU_PLAYER_DATA_H__
