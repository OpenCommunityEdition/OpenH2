/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_utilities.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/player_configuration_cache.h"
#include "networking/network_time.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\online_menu_player_data.cpp"

enum
{
	k_maximum_friend_entries = 100,
	k_maximum_clan_entries = 120,
	k_maximum_clan_display_cache_entries = 300,
	k_maximum_received_clan_invites = 20,
	k_maximum_player_clans = 8,
	k_clan_refresh_interval_ms = 60000,
	k_presence_group_friends = 'frnd',
	k_presence_group_clan = 'clan',

	/* the friends list decides these, what comes from elsewhere adds only the others */
	k_friends_list_presence_flags =
		FLAG(_online_presence_online_bit) |
		FLAG(_online_presence_voice_bit) |
		FLAG(_online_presence_playing_bit) |
		FLAG(_online_presence_joinable_bit) |
		FLAG(_online_presence_received_friend_request_bit) |
		FLAG(_online_presence_received_game_invite_same_title_bit) |
		FLAG(_online_presence_received_game_invite_bit)
};

/* ---------- macros */

#define ONLINE_XUID_VALID(xuid) ((xuid)->userid != 0)

/* ---------- types */

struct s_clan_list_item_datum : s_datum_header
{
	long clan_member_datum_index;
};

/* These two are kept in data arrays, but have no datum header: the user id overwrites the identifier. */

struct s_player_xuid_clan_xuid_mapping_data
{
	unsigned __int64 player_xuid_userid;
	s_xuid clan_xuid;
};

struct s_clan_display_data
{
	unsigned __int64 clan_xuid_userid;
	wchar_t clan_name[k_maximum_clan_name_length];
};

struct s_online_player_data_globals
{
	e_controller_index controller;
	s_data_array *friend_data;
	s_data_array *clan_member_data;
	s_data_array *clan_member_display_order;
	s_data_array *player_xuid_clan_xuid_data;
	s_data_array *clan_display_data;
	long presence_task_index;
	long friend_enumeration_task_index;
	long clan_enumeration_task_index;
	dword last_clan_refresh_time;
	long friend_list_single_player_clan_search_task;
	long clan_list_single_player_clan_search_task;
	long recent_player_list_single_player_clan_search_task;
	s_xuid current_friend_clan_lookup_xuid;
	s_xuid current_clanmate_clan_lookup_xuid;
	s_xuid current_recent_player_clan_lookup_xuid;
	dword init_time;
	s_online_clan driver_clan;
	bool has_clan;
	bool clan_list_enumerated;
};

/* ---------- prototypes */

static void online_menu_dispose_friends_and_clan_data_internal(bool dispose_data_arrays);
static void update_friends();
static void update_clan();
static void online_menu_sort_clan_list();
static bool compare_clan_datums(void const *a, void const *b, void const *context);
static void update_presence();
static void update_individual_player_clan_properties();
static void resubmit_presence_groups();
static void build_online_menu_clan_member_datum_from_online_clan_member(s_online_menu_clan_member_datum *datum, s_clan_member const *member, long index);
static void add_magic_first_clan_list_item();
static long add_received_clan_invites(s_xuid *existing_member_xuids, long member_count);
static void add_player_xuid_clan_xuid_mapping(s_player_xuid_clan_xuid_mapping_data const *mapping);
static void add_clan_display_data(s_clan_display_data const *display_data);
static bool get_player_clan_xuid(s_xuid const *player_xuid, s_xuid *clan_xuid);
static bool get_clan_display_name(s_xuid const *clan_xuid, wchar_t clan_name[k_maximum_clan_name_length]);

/* ---------- globals */

static s_online_player_data_globals g_online_player_data_globals =
{
	k_no_controller,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NONE,
	NONE,
	NONE,
	0,
	NONE,
	NONE,
	NONE,
};

/* ---------- code */

void online_menu_initialize_friends_and_clan_data(e_controller_index controller)
{
	match_assert(THIS_FILE, 136, 0<=controller && controller<k_number_of_controllers);

	g_online_player_data_globals.has_clan = user_interface_controller_get_xbox_live_clan(controller, &g_online_player_data_globals.driver_clan);

	match_assert(THIS_FILE, 152, g_online_player_data_globals.presence_task_index==NONE && g_online_player_data_globals.friend_enumeration_task_index==NONE && g_online_player_data_globals.clan_enumeration_task_index==NONE && g_online_player_data_globals.friend_list_single_player_clan_search_task==NONE && g_online_player_data_globals.clan_list_single_player_clan_search_task==NONE && g_online_player_data_globals.recent_player_list_single_player_clan_search_task==NONE);

	g_online_player_data_globals.controller = controller;

	s_online_menu_friend_datum *datum;
	long index;

	if (g_online_player_data_globals.friend_data == NULL)
	{
		g_online_player_data_globals.friend_data = user_interface_data_new_tracked(
			"friends list",
			k_maximum_friend_entries + 1,
			sizeof(s_online_menu_friend_datum),
			THIS_FILE,
			162);
		match_assert(THIS_FILE, 163, g_online_player_data_globals.friend_data!=NULL);

		if (g_online_player_data_globals.friend_data != NULL)
		{
			data_make_valid(g_online_player_data_globals.friend_data);
		}
	}

	index = datum_new(g_online_player_data_globals.friend_data);
	datum = DATUM_GET(g_online_player_data_globals.friend_data, index, s_online_menu_friend_datum);
	datum->xuid.userid = 0;
	datum->gamertag[0] = '\0';
	datum->display_name[0] = L'\0';

	if (g_online_player_data_globals.clan_member_data == NULL)
	{
		g_online_player_data_globals.clan_member_data = user_interface_data_new_tracked(
			"clan members list",
			k_maximum_clan_entries + 1,
			sizeof(s_online_menu_clan_member_datum),
			THIS_FILE,
			184);
		match_assert(THIS_FILE, 185, g_online_player_data_globals.clan_member_data!=NULL);

		if (g_online_player_data_globals.clan_member_data != NULL)
		{
			data_make_valid(g_online_player_data_globals.clan_member_data);
		}
	}

	if (g_online_player_data_globals.clan_member_display_order == NULL)
	{
		g_online_player_data_globals.clan_member_display_order = user_interface_data_new_tracked(
			"clan members list",
			k_maximum_clan_entries + 1,
			sizeof(s_clan_list_item_datum),
			THIS_FILE,
			199);
		match_assert(THIS_FILE, 200, g_online_player_data_globals.clan_member_data!=NULL);

		if (g_online_player_data_globals.clan_member_display_order != NULL)
		{
			data_make_valid(g_online_player_data_globals.clan_member_display_order);
		}
	}

	if (g_online_player_data_globals.clan_member_data != NULL && g_online_player_data_globals.clan_member_display_order != NULL)
	{
		add_magic_first_clan_list_item();
	}

	if (g_online_player_data_globals.player_xuid_clan_xuid_data == NULL)
	{
		g_online_player_data_globals.player_xuid_clan_xuid_data = user_interface_data_new_tracked(
			"player xuid - clan xuid mapping",
			k_maximum_clan_display_cache_entries,
			sizeof(s_player_xuid_clan_xuid_mapping_data),
			THIS_FILE,
			220);
		match_assert(THIS_FILE, 221, g_online_player_data_globals.player_xuid_clan_xuid_data!=NULL);

		if (g_online_player_data_globals.player_xuid_clan_xuid_data != NULL)
		{
			data_make_valid(g_online_player_data_globals.player_xuid_clan_xuid_data);
		}
	}

	if (g_online_player_data_globals.clan_display_data == NULL)
	{
		g_online_player_data_globals.clan_display_data = user_interface_data_new_tracked(
			"clan display data",
			k_maximum_clan_display_cache_entries,
			sizeof(s_clan_display_data),
			THIS_FILE,
			235);
		match_assert(THIS_FILE, 236, g_online_player_data_globals.clan_display_data!=NULL);

		if (g_online_player_data_globals.clan_display_data != NULL)
		{
			data_make_valid(g_online_player_data_globals.clan_display_data);
		}
	}

	g_online_player_data_globals.presence_task_index = online_presence_task_initialize(controller);
	g_online_player_data_globals.friend_enumeration_task_index = online_buddylist_enumerate(controller);

	if (g_online_player_data_globals.has_clan)
	{
		g_online_player_data_globals.last_clan_refresh_time = network_time_get();
		g_online_player_data_globals.clan_enumeration_task_index = online_clan_members_get(controller, &g_online_player_data_globals.driver_clan.xuid);
	}
	else
	{
		g_online_player_data_globals.last_clan_refresh_time = 0;
	}

	g_online_player_data_globals.init_time = user_interface_milliseconds();

	c_recent_player_iterator iterator;
	iterator.begin();

	s_cached_player_configuration configuration;
	while (iterator.get_next_recent_player(&configuration))
	{
		s_xuid const *xuid = (s_xuid const *)&configuration.identifier;
		if (ONLINE_XUID_VALID((s_xuid const *)&configuration.identifier) &&
			!online_xuid_is_guest_account((s_xuid const *)&configuration.identifier) &&
			!online_xuid_is_team(xuid) &&
			configuration.player_name[0] != L'\0')
		{
			csmemcpy(&g_online_player_data_globals.current_recent_player_clan_lookup_xuid, xuid, sizeof(s_xuid));
			break;
		}
	}
}

void online_menu_update_friends_and_clan_data()
{
	if (g_online_player_data_globals.controller >= 0 &&
		g_online_player_data_globals.controller < k_number_of_controllers &&
		user_interface_controller_xbox_live_account_signed_in(g_online_player_data_globals.controller))
	{
		update_friends();
		update_clan();
		update_presence();
		update_individual_player_clan_properties();
	}
}

void online_menu_dispose_friends_and_clan_data()
{
	online_menu_dispose_friends_and_clan_data_internal(true);
}

s_data_array *online_menu_get_friends_data()
{
	return g_online_player_data_globals.friend_data;
}

bool online_menu_friends_list_enumerated()
{
	bool result = false;

	if (g_online_player_data_globals.friend_enumeration_task_index != NONE &&
		g_online_player_data_globals.friend_data != NULL)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.friend_enumeration_task_index);
		if (status == _online_task_partial_results_available || status == _online_task_complete_success)
		{
			result = true;
		}
	}

	return result;
}

bool online_menu_clan_list_enumerated()
{
	if (g_online_player_data_globals.has_clan)
	{
		return g_online_player_data_globals.clan_list_enumerated;
	}

	return true;
}

s_data_array *online_menu_get_clan_data()
{
	return g_online_player_data_globals.clan_member_data;
}

s_data_array *online_menu_get_clan_display_order()
{
	return g_online_player_data_globals.clan_member_display_order;
}

bool online_menu_get_clan(s_online_clan *clan)
{
	match_assert(THIS_FILE, 371, clan!=NULL);

	if (g_online_player_data_globals.has_clan)
	{
		csmemcpy(clan, &g_online_player_data_globals.driver_clan, sizeof(s_online_clan));
	}
	else
	{
		csmemset(clan, 0, sizeof(s_online_clan));
	}

	return g_online_player_data_globals.has_clan;
}

void online_menu_clear_driver_clan_data()
{
	g_online_player_data_globals.has_clan = false;
	csmemset(&g_online_player_data_globals.driver_clan, 0, sizeof(s_online_clan));
}

bool online_menu_get_driver_clan_member_data(s_clan_member *member)
{
	return user_interface_controller_get_xbox_live_clan_member_data(g_online_player_data_globals.controller, member);
}

bool online_user_is_in_friends_list(s_xuid const *xuid)
{
	bool result = false;

	if (g_online_player_data_globals.friend_data != NULL && ONLINE_XUID_VALID(xuid))
	{
		match_assert(THIS_FILE, 406, xuid!=NULL);

		c_data_iterator<s_online_menu_friend_datum> iterator;
		iterator.begin(g_online_player_data_globals.friend_data);
		while (iterator.next() && !result)
		{
			s_online_menu_friend_datum *datum = iterator.get_datum();
			result = online_users_are_identical(&datum->xuid, xuid, false);
		}
	}

	return result;
}

bool online_user_is_in_clan_list(s_xuid const *xuid)
{
	bool result = false;

	match_assert(THIS_FILE, 425, xuid!=NULL);

	if (g_online_player_data_globals.clan_member_data != NULL && ONLINE_XUID_VALID(xuid))
	{
		c_data_iterator<s_online_menu_clan_member_datum> iterator;
		iterator.begin(g_online_player_data_globals.clan_member_data);
		while (iterator.next() && !result)
		{
			s_online_menu_clan_member_datum *datum = iterator.get_datum();
			result = online_users_are_identical(&datum->xuid, xuid, false);
		}
	}

	return result;
}

bool online_menu_is_last_overlord_in_clan(e_controller_index controller, s_xuid const *clan_xuid)
{
	bool is_last = false;
	s_clan_member member;

	if (user_interface_controller_get_xbox_live_clan_member_data(controller, &member) &&
		member.properties.privilege_level == _game_clan_privilege_level_overlord &&
		g_online_player_data_globals.clan_member_data != NULL)
	{
		is_last = true;

		c_data_iterator<s_online_menu_clan_member_datum> iterator;
		iterator.begin(g_online_player_data_globals.clan_member_data);
		while (iterator.next())
		{
			s_online_menu_clan_member_datum *datum = iterator.get_datum();
			if (ONLINE_XUID_VALID(&datum->xuid) &&
				datum->privilege_level == _game_clan_privilege_level_overlord &&
				online_users_are_identical(&datum->clan_xuid, clan_xuid, false))
			{
				is_last = false;
				break;
			}
		}
	}

	return is_last;
}

bool online_user_has_clan(s_xuid const *player_xuid, s_xuid *clan_xuid, wchar_t clan_name[k_maximum_clan_name_length])
{
	bool result = false;

	match_assert(THIS_FILE, 483, player_xuid!=NULL);
	match_assert(THIS_FILE, 484, clan_xuid!=NULL);
	match_assert(THIS_FILE, 485, clan_name!=NULL);

	if (ONLINE_XUID_VALID(player_xuid) && get_player_clan_xuid(player_xuid, clan_xuid))
	{
		if (!get_clan_display_name(clan_xuid, clan_name))
		{
			clan_name[0] = L'\0';
		}
		result = true;
	}

	return result;
}

void online_user_get_useful_presence_info(
	s_xuid const *xuid,
	bool *is_friend,
	bool *is_clanmate,
	dword *presence_flags,
	dword *title_id,
	bool *session_id_valid,
	_XONLINE_FRIEND *out_friend)
{
	byte zero_session_id[8] = { 0 };

	match_assert(THIS_FILE, 511, xuid!=NULL);
	match_assert(THIS_FILE, 512, is_friend!=NULL);
	match_assert(THIS_FILE, 513, is_clanmate!=NULL);
	match_assert(THIS_FILE, 514, presence_flags!=NULL);
	match_assert(THIS_FILE, 515, title_id!=NULL);
	match_assert(THIS_FILE, 516, session_id_valid!=NULL);

	*is_friend = false;
	*is_clanmate = false;
	*presence_flags = 0;
	*title_id = 0;
	*session_id_valid = false;

	if (out_friend != NULL)
	{
		csmemset(out_friend, 0, sizeof(_XONLINE_FRIEND));
	}

	if (g_online_player_data_globals.friend_data != NULL && ONLINE_XUID_VALID(xuid))
	{
		c_data_iterator<s_online_menu_friend_datum> iterator;
		iterator.begin(g_online_player_data_globals.friend_data);
		while (iterator.next() && !*is_friend)
		{
			s_online_menu_friend_datum *datum = iterator.get_datum();
			*is_friend = online_users_are_identical(&datum->xuid, xuid, false);
			if (*is_friend)
			{
				*presence_flags |= datum->presence_flags;
				*title_id = datum->title_id;
				*session_id_valid = csmemcmp(&datum->session_id, zero_session_id, sizeof(zero_session_id)) != 0;
				if (out_friend != NULL)
				{
					online_menu_friend_datum_to_online_friend(datum, out_friend);
				}
			}
		}
	}

	if (g_online_player_data_globals.clan_member_data != NULL && ONLINE_XUID_VALID(xuid))
	{
		bool is_established_friend = *is_friend &&
			!TEST_BIT(*presence_flags, _online_presence_sent_friend_request_bit) &&
			!TEST_BIT(*presence_flags, _online_presence_received_friend_request_bit);

		c_data_iterator<s_online_menu_clan_member_datum> iterator;
		iterator.begin(g_online_player_data_globals.clan_member_data);
		while (iterator.next() && !*is_clanmate)
		{
			s_online_menu_clan_member_datum *datum = iterator.get_datum();
			*is_clanmate = online_users_are_identical(&datum->xuid, xuid, false);
			if (*is_clanmate)
			{
				if (!is_established_friend)
				{
					*presence_flags |= datum->presence_flags;
				}
				if (!*is_friend)
				{
					*title_id = datum->title_id;
					*session_id_valid = csmemcmp(&datum->session_id, zero_session_id, sizeof(zero_session_id)) != 0;
					if (out_friend != NULL)
					{
						online_menu_friend_datum_to_online_friend(datum, out_friend);
					}
				}
			}
		}
	}
}

void online_user_get_title_name_from_title_id(dword title_id, wchar_t *title_name, long title_name_length)
{
	match_assert(THIS_FILE, 592, title_name!=NULL);
	match_assert(THIS_FILE, 593, title_name_length>0);

	title_name[0] = L'\0';

	if (title_id != 0)
	{
		online_get_title_name_string(title_id, title_name, title_name_length);
	}
}

void online_menu_friend_datum_to_online_friend(s_online_menu_friend_datum const *datum, _XONLINE_FRIEND *out_friend)
{
	match_assert(THIS_FILE, 608, datum!=NULL);
	match_assert(THIS_FILE, 609, out_friend!=NULL);

	csmemset(out_friend, 0, sizeof(_XONLINE_FRIEND));
	csmemcpy(&out_friend->xuid, &datum->xuid, sizeof(s_xuid));
	csstrnzcpy(out_friend->szGamertag, datum->gamertag, sizeof(out_friend->szGamertag));
	out_friend->dwFriendState = online_build_friend_state_flags_from_presence(datum->presence_flags);
	csmemcpy(&out_friend->sessionID, &datum->session_id, sizeof(out_friend->sessionID));
	out_friend->dwTitleID = datum->title_id;
	out_friend->StateDataSize = (byte)MIN(datum->state_data_size, k_online_menu_state_data_size);
	csmemcpy(out_friend->StateData, datum->state_data, k_online_menu_state_data_size);
}

void online_menu_force_data_refresh()
{
	e_controller_index controller = g_online_player_data_globals.controller;
	online_menu_dispose_friends_and_clan_data_internal(true);
	online_menu_initialize_friends_and_clan_data(controller);
	user_interface_controller_force_update_clan_data(controller);
	update_friends();
	update_clan();
	update_presence();
	update_individual_player_clan_properties();
}

static void online_menu_dispose_friends_and_clan_data_internal(bool dispose_data_arrays)
{
	g_online_player_data_globals.controller = k_no_controller;

	if (dispose_data_arrays)
	{
		if (g_online_player_data_globals.friend_data != NULL)
		{
			data_dispose(g_online_player_data_globals.friend_data, THIS_FILE, 659);
			g_online_player_data_globals.friend_data = NULL;
		}
		if (g_online_player_data_globals.clan_member_data != NULL)
		{
			data_dispose(g_online_player_data_globals.clan_member_data, THIS_FILE, 665);
			g_online_player_data_globals.clan_member_data = NULL;
		}
		if (g_online_player_data_globals.clan_member_display_order != NULL)
		{
			data_dispose(g_online_player_data_globals.clan_member_display_order, THIS_FILE, 671);
			g_online_player_data_globals.clan_member_display_order = NULL;
		}
		if (g_online_player_data_globals.player_xuid_clan_xuid_data != NULL)
		{
			data_dispose(g_online_player_data_globals.player_xuid_clan_xuid_data, THIS_FILE, 677);
			g_online_player_data_globals.player_xuid_clan_xuid_data = NULL;
		}
		if (g_online_player_data_globals.clan_display_data != NULL)
		{
			data_dispose(g_online_player_data_globals.clan_display_data, THIS_FILE, 683);
			g_online_player_data_globals.clan_display_data = NULL;
			g_online_player_data_globals.clan_list_enumerated = false;
		}
	}
	else
	{
		data_delete_all(g_online_player_data_globals.friend_data);
		data_delete_all(g_online_player_data_globals.clan_member_data);
		data_delete_all(g_online_player_data_globals.clan_member_display_order);
		g_online_player_data_globals.clan_list_enumerated = false;
	}

	if (g_online_player_data_globals.presence_task_index != NONE)
	{
		online_task_dispose(g_online_player_data_globals.presence_task_index);
		g_online_player_data_globals.presence_task_index = NONE;
	}
	if (g_online_player_data_globals.friend_enumeration_task_index != NONE)
	{
		online_task_dispose(g_online_player_data_globals.friend_enumeration_task_index);
		g_online_player_data_globals.friend_enumeration_task_index = NONE;
	}
	if (g_online_player_data_globals.clan_enumeration_task_index != NONE)
	{
		online_task_dispose(g_online_player_data_globals.clan_enumeration_task_index);
		g_online_player_data_globals.clan_enumeration_task_index = NONE;
	}
	if (g_online_player_data_globals.friend_list_single_player_clan_search_task != NONE)
	{
		online_task_dispose(g_online_player_data_globals.friend_list_single_player_clan_search_task);
		g_online_player_data_globals.friend_list_single_player_clan_search_task = NONE;
	}
	if (g_online_player_data_globals.clan_list_single_player_clan_search_task != NONE)
	{
		online_task_dispose(g_online_player_data_globals.clan_list_single_player_clan_search_task);
		g_online_player_data_globals.clan_list_single_player_clan_search_task = NONE;
	}
	if (g_online_player_data_globals.recent_player_list_single_player_clan_search_task != NONE)
	{
		online_task_dispose(g_online_player_data_globals.recent_player_list_single_player_clan_search_task);
		g_online_player_data_globals.recent_player_list_single_player_clan_search_task = NONE;
	}

	csmemset(&g_online_player_data_globals.current_friend_clan_lookup_xuid, 0, sizeof(s_xuid));
	csmemset(&g_online_player_data_globals.current_clanmate_clan_lookup_xuid, 0, sizeof(s_xuid));
	csmemset(&g_online_player_data_globals.current_recent_player_clan_lookup_xuid, 0, sizeof(s_xuid));
	csmemset(&g_online_player_data_globals.driver_clan, 0, sizeof(s_online_clan));
	g_online_player_data_globals.init_time = 0;
	g_online_player_data_globals.has_clan = false;
}

static void update_friends()
{
	if (g_online_player_data_globals.friend_enumeration_task_index != NONE &&
		g_online_player_data_globals.friend_data != NULL)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.friend_enumeration_task_index);
		if (status == _online_task_partial_results_available || status == _online_task_complete_success)
		{
			s_online_menu_friend_datum *sentinel;
			_XONLINE_FRIEND friends[k_maximum_friend_entries];
			long friend_count = online_buddylist_get(g_online_player_data_globals.friend_enumeration_task_index, friends);
			long old_count = g_online_player_data_globals.friend_data->actual_count - 1;

			data_delete_all(g_online_player_data_globals.friend_data);

			if (friend_count > 0)
			{
				for (long index = 0; index < friend_count; index++)
				{
					s_online_menu_friend_datum *datum = DATUM_GET(g_online_player_data_globals.friend_data, datum_new(g_online_player_data_globals.friend_data), s_online_menu_friend_datum);
					s_online_user_presence presence;
					online_buddylist_build_presence_for_friend(&friends[index], &presence);

					datum->list_index = (short)index;
					csmemcpy(&datum->xuid, online_friend_get_xuid(&friends[index]), sizeof(s_xuid));
					csstrnzcpy(datum->gamertag, online_friend_get_gamertag(&friends[index]), sizeof(datum->gamertag));
					ascii_string_to_wchar_string(datum->gamertag, datum->display_name, k_online_menu_display_name_buffer_length);
					datum->presence_flags = presence.flags;
					csmemcpy(&datum->session_id, &presence.session_id, sizeof(datum->session_id));
					datum->title_id = presence.title_id;
					datum->state_data_size = friends[index].StateDataSize;
					csmemcpy(datum->state_data, friends[index].StateData, k_online_menu_state_data_size);

					if (!get_player_clan_xuid(&datum->xuid, &datum->clan_xuid))
					{
						csmemset(&datum->clan_xuid, 0, sizeof(s_xuid));
					}
					else
					{
						wchar_t clan_name[k_maximum_clan_name_length];
						if (get_clan_display_name(&datum->clan_xuid, clan_name))
						{
							c_static_wchar_string<256> format_string;
							wchar_t gamertag_wide[k_online_menu_display_name_buffer_length];
							ascii_string_to_wchar_string(datum->gamertag, gamertag_wide, k_online_menu_display_name_buffer_length);
							user_interface_global_string_get(_string_id_player_gamertag_clan_format_string, &format_string);
							usnzprintf(datum->display_name, k_online_menu_display_name_buffer_length, format_string.get_string(), gamertag_wide, clan_name);
						}
					}
				}

				if (friend_count != old_count && friend_count > 0)
				{
					resubmit_presence_groups();
				}
			}

			sentinel = DATUM_GET(g_online_player_data_globals.friend_data, datum_new(g_online_player_data_globals.friend_data), s_online_menu_friend_datum);
			sentinel->xuid.userid = 0;
			sentinel->gamertag[0] = '\0';
			sentinel->display_name[0] = L'\0';
		}
		else if (status != _online_task_in_progress)
		{
			online_task_dispose(g_online_player_data_globals.friend_enumeration_task_index);
			g_online_player_data_globals.friend_enumeration_task_index = NONE;
		}
	}
}

static void update_clan()
{
	if (g_online_player_data_globals.clan_member_data != NULL &&
		g_online_player_data_globals.clan_member_display_order != NULL)
	{
		long old_count = g_online_player_data_globals.clan_member_data->actual_count;

		if (g_online_player_data_globals.clan_enumeration_task_index != NONE)
		{
			e_online_task_status status = online_task_get_status(g_online_player_data_globals.clan_enumeration_task_index);
			if (status == _online_task_partial_results_available || status == _online_task_complete_success)
			{
				long member_count = k_maximum_friend_entries;
				_XONLINE_USER user;
				s_xuid member_xuids[k_maximum_friend_entries];

				user_interface_controller_get_xbox_live_account(g_online_player_data_globals.controller, &user);
				online_clan_members_enumerate(g_online_player_data_globals.clan_enumeration_task_index, &member_count, member_xuids);

				data_delete_all(g_online_player_data_globals.clan_member_data);
				data_delete_all(g_online_player_data_globals.clan_member_display_order);
				g_online_player_data_globals.clan_list_enumerated = false;

				bool has_clan;
				long invite_count = add_received_clan_invites(member_xuids, member_count);

				if (member_count > 0)
				{
					s_online_clan clan;
					has_clan = online_menu_get_clan(&clan);

					for (long index = 0; index < member_count; index++)
					{
						s_clan_member member;
						online_clan_member_get_details(g_online_player_data_globals.clan_enumeration_task_index, &member_xuids[index], &member);

						if (online_users_are_identical(&member.xuid, (s_xuid const *)&user, false))
						{
							continue;
						}

						long datum_index = datum_new(g_online_player_data_globals.clan_member_data);
						s_clan_list_item_datum *display_order;
						{
							s_online_menu_clan_member_datum *clan_datum = DATUM_GET(g_online_player_data_globals.clan_member_data, datum_index, s_online_menu_clan_member_datum);
							display_order = DATUM_GET(g_online_player_data_globals.clan_member_display_order, datum_new(g_online_player_data_globals.clan_member_display_order), s_clan_list_item_datum);
							display_order->clan_member_datum_index = datum_index;

							build_online_menu_clan_member_datum_from_online_clan_member(clan_datum, &member, index + invite_count);
							ascii_string_to_wchar_string(clan_datum->gamertag, clan_datum->display_name, k_online_menu_display_name_buffer_length);

							if (has_clan &&
								!TEST_BIT(clan_datum->presence_flags, _online_presence_received_clan_request_bit) &&
								!TEST_BIT(clan_datum->presence_flags, _online_presence_sent_clan_request_bit))
							{
								c_static_wchar_string<256> privilege_string;
								c_static_wchar_string<256> format_string;
								wchar_t gamertag_wide[k_online_menu_display_name_buffer_length];

								csmemcpy(&clan_datum->clan_xuid, &clan.xuid, sizeof(s_xuid));
								ascii_string_to_wchar_string(clan_datum->gamertag, gamertag_wide, k_online_menu_display_name_buffer_length);
								online_menu_clan_member_privilege_level_to_string(clan_datum->privilege_level, &privilege_string);
								user_interface_global_string_get(_string_id_player_gamertag_clan_level_format_string, &format_string);
								usnzprintf(clan_datum->display_name, k_online_menu_display_name_buffer_length, format_string.get_string(), gamertag_wide, privilege_string.get_string());
							}
							else if (get_player_clan_xuid(&clan_datum->xuid, &clan_datum->clan_xuid))
							{
								wchar_t clan_name[k_maximum_clan_name_length];
								if (get_clan_display_name(&clan_datum->clan_xuid, clan_name))
								{
									c_static_wchar_string<256> format_string;
									wchar_t gamertag_wide[k_online_menu_display_name_buffer_length];
									ascii_string_to_wchar_string(clan_datum->gamertag, gamertag_wide, k_online_menu_display_name_buffer_length);
									user_interface_global_string_get(_string_id_player_gamertag_clan_format_string, &format_string);
									usnzprintf(clan_datum->display_name, k_online_menu_display_name_buffer_length, format_string.get_string(), gamertag_wide, clan_name);
								}
							}
							else
							{
								csmemset(&clan_datum->clan_xuid, 0, sizeof(s_xuid));
							}
						}
					}
				}

				g_online_player_data_globals.clan_list_enumerated = true;
				add_magic_first_clan_list_item();
				online_menu_sort_clan_list();

				if (status == _online_task_complete_success)
				{
					online_task_dispose(g_online_player_data_globals.clan_enumeration_task_index);
					g_online_player_data_globals.clan_enumeration_task_index = NONE;
				}
			}
			else if (status != _online_task_in_progress)
			{
				online_task_dispose(g_online_player_data_globals.clan_enumeration_task_index);
				g_online_player_data_globals.clan_enumeration_task_index = NONE;
			}
		}
		else if (!g_online_player_data_globals.has_clan)
		{
			if (!user_interface_controller_clan_search_in_progress(g_online_player_data_globals.controller))
			{
				g_online_player_data_globals.has_clan = user_interface_controller_get_xbox_live_clan(
					g_online_player_data_globals.controller,
					&g_online_player_data_globals.driver_clan);

				if (!g_online_player_data_globals.has_clan)
				{
					data_delete_all(g_online_player_data_globals.clan_member_data);
					data_delete_all(g_online_player_data_globals.clan_member_display_order);
					g_online_player_data_globals.clan_list_enumerated = false;
					add_received_clan_invites(NULL, 0);
					add_magic_first_clan_list_item();
				}
				else
				{
					g_online_player_data_globals.last_clan_refresh_time = network_time_get();
					g_online_player_data_globals.clan_enumeration_task_index = online_clan_members_get(
						g_online_player_data_globals.controller,
						&g_online_player_data_globals.driver_clan.xuid);
				}
			}
		}
		else
		{
			if (!user_interface_controller_clan_search_in_progress(g_online_player_data_globals.controller) &&
				network_time_since(g_online_player_data_globals.last_clan_refresh_time) > k_clan_refresh_interval_ms)
			{
				g_online_player_data_globals.has_clan = user_interface_controller_get_xbox_live_clan(
					g_online_player_data_globals.controller,
					&g_online_player_data_globals.driver_clan);

				if (g_online_player_data_globals.has_clan)
				{
					g_online_player_data_globals.last_clan_refresh_time = network_time_get();
					g_online_player_data_globals.clan_enumeration_task_index = online_clan_members_get(
						g_online_player_data_globals.controller,
						&g_online_player_data_globals.driver_clan.xuid);
				}
			}
		}

		if (g_online_player_data_globals.clan_member_data->actual_count != old_count)
		{
			resubmit_presence_groups();
		}
	}
}

static void online_menu_sort_clan_list()
{
	if (g_online_player_data_globals.clan_member_data != NULL &&
		g_online_player_data_globals.clan_member_display_order != NULL &&
		g_online_player_data_globals.clan_member_data->count > 2)
	{
		match_assert(THIS_FILE, 957, g_online_player_data_globals.clan_member_display_order->count<=k_maximum_clan_entries);
		match_assert(THIS_FILE, 958, g_online_player_data_globals.clan_member_data->count<=k_maximum_clan_entries);
		match_assert(THIS_FILE, 959, g_online_player_data_globals.clan_member_display_order->size==sizeof(s_clan_list_item_datum));

		short identifiers[k_maximum_clan_entries + 1];

		match_assert(THIS_FILE, 963, NUMBEROF(identifiers)>=g_online_player_data_globals.clan_member_display_order->count);

		for (long index = 0; index < g_online_player_data_globals.clan_member_display_order->count - 1; index++)
		{
			s_clan_list_item_datum *datum = (s_clan_list_item_datum *)datum_try_and_get_absolute(g_online_player_data_globals.clan_member_display_order, index);
			if (datum != NULL)
			{
				identifiers[index] = datum->identifier;
			}
		}

		qsort_elements(
			g_online_player_data_globals.clan_member_display_order->data,
			g_online_player_data_globals.clan_member_display_order->count - 1,
			sizeof(s_clan_list_item_datum),
			compare_clan_datums,
			NULL);

		for (long index = 0; index < g_online_player_data_globals.clan_member_display_order->count - 1; index++)
		{
			s_clan_list_item_datum *datum = (s_clan_list_item_datum *)datum_try_and_get_absolute(g_online_player_data_globals.clan_member_display_order, index);
			if (datum != NULL)
			{
				datum->identifier = identifiers[index];
			}
		}
	}
}

static bool compare_clan_datums(void const *a, void const *b, void const *context)
{
	s_clan_list_item_datum const *list_item_datum_a;
	bool b_is_recruiting;
	bool a_is_recruiting;
	s_clan_list_item_datum const *list_item_datum_b;
	bool result = false;
	bool a_sent_clan_request;
	bool message_a;
	s_online_menu_clan_member_datum *a_clan;
	bool has_received_any_game_invite_a;
	bool message_b;
	bool has_received_any_game_invite_b;
	bool online_b;
	bool b_sent_clan_request;
	bool online_a;
	bool compare_gamertags;
	s_online_menu_clan_member_datum *b_clan;

	list_item_datum_a = (s_clan_list_item_datum const *)a;
	list_item_datum_b = (s_clan_list_item_datum const *)b;
	a_clan = DATUM_GET(g_online_player_data_globals.clan_member_data, list_item_datum_a->clan_member_datum_index, s_online_menu_clan_member_datum);
	b_clan = DATUM_GET(g_online_player_data_globals.clan_member_data, list_item_datum_b->clan_member_datum_index, s_online_menu_clan_member_datum);

	message_a = TEST_BIT(a_clan->presence_flags, _online_presence_received_message_bit);
	message_b = TEST_BIT(b_clan->presence_flags, _online_presence_received_message_bit);
	has_received_any_game_invite_a = TEST_BIT(a_clan->presence_flags, _online_presence_received_game_invite_same_title_bit) || TEST_BIT(a_clan->presence_flags, _online_presence_received_game_invite_bit);
	has_received_any_game_invite_b = TEST_BIT(b_clan->presence_flags, _online_presence_received_game_invite_same_title_bit) || TEST_BIT(b_clan->presence_flags, _online_presence_received_game_invite_bit);
	a_sent_clan_request = TEST_BIT(a_clan->presence_flags, _online_presence_sent_clan_request_bit);
	b_sent_clan_request = TEST_BIT(b_clan->presence_flags, _online_presence_sent_clan_request_bit);
	a_is_recruiting = TEST_BIT(a_clan->presence_flags, _online_presence_received_clan_request_bit);
	b_is_recruiting = TEST_BIT(b_clan->presence_flags, _online_presence_received_clan_request_bit);
	online_a = TEST_BIT(a_clan->presence_flags, _online_presence_online_bit);
	online_b = TEST_BIT(b_clan->presence_flags, _online_presence_online_bit);
	compare_gamertags = false;

	if (a_is_recruiting || b_is_recruiting)
	{
		if (b_is_recruiting && !a_is_recruiting)
		{
			result = true;
		}
		else if (a_is_recruiting && !b_is_recruiting)
		{
			result = false;
		}
		else
		{
			compare_gamertags = true;
		}
	}
	else if (a_sent_clan_request || b_sent_clan_request)
	{
		if (a_sent_clan_request && !b_sent_clan_request)
		{
			result = true;
		}
		else if (b_sent_clan_request && !a_sent_clan_request)
		{
			result = false;
		}
		else
		{
			compare_gamertags = true;
		}
	}
	else if (online_b && !online_a)
	{
		result = true;
	}
	else if (online_a && !online_b)
	{
		result = false;
	}
	else if (has_received_any_game_invite_b && !has_received_any_game_invite_a)
	{
		result = true;
	}
	else if (has_received_any_game_invite_a && !has_received_any_game_invite_b)
	{
		result = false;
	}
	else if (message_b && !message_a)
	{
		result = true;
	}
	else if (message_a && !message_b)
	{
		result = false;
	}
	else
	{
		compare_gamertags = true;
	}

	if (compare_gamertags)
	{
		if (strncmp_debug(a_clan->gamertag, b_clan->gamertag, sizeof(a_clan->gamertag)) > 0)
		{
			result = true;
		}
	}

	return result;
}

static void update_presence()
{
	if (g_online_player_data_globals.presence_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.presence_task_index);
		if (status == _online_task_partial_results_available || status == _online_task_complete_success)
		{
			long friend_count = g_online_player_data_globals.friend_data != NULL ? g_online_player_data_globals.friend_data->actual_count : 0;
			long clan_member_count = g_online_player_data_globals.clan_member_data != NULL ? g_online_player_data_globals.clan_member_data->actual_count : 0;
			c_data_iterator<s_online_menu_friend_datum> friend_iterator;
			long test_friend;
			long test_clan_mate;
			c_data_iterator<s_online_menu_clan_member_datum> clan_iterator;

			_XONLINE_USER local_user;
			user_interface_controller_get_xbox_live_account(g_online_player_data_globals.controller, &local_user);
			s_xuid const *self_xuid = online_user_get_xuid(&local_user);

			s_online_user_presence friends_presence_data[k_maximum_friend_entries + 1];
			s_online_user_presence clan_presence_data[k_maximum_clan_entries + 1];

			if (friend_count > 0)
			{
				online_presence_get_latest(g_online_player_data_globals.presence_task_index, k_presence_group_friends, friend_count, friends_presence_data);
			}
			if (clan_member_count > 0)
			{
				online_presence_get_latest(g_online_player_data_globals.presence_task_index, k_presence_group_clan, clan_member_count, clan_presence_data);
			}

			for (test_friend = 0; test_friend < friend_count; test_friend++)
			{
				match_assert(THIS_FILE, 1233, test_friend<NUMBEROF(friends_presence_data));

				for (test_clan_mate = 0; test_clan_mate < clan_member_count; test_clan_mate++)
				{
					match_assert(THIS_FILE, 1237, test_clan_mate<NUMBEROF(clan_presence_data));

					if (online_users_are_identical(&clan_presence_data[test_clan_mate].xuid, &friends_presence_data[test_friend].xuid, false))
					{
						dword combined_flags = clan_presence_data[test_clan_mate].flags | friends_presence_data[test_friend].flags;
						clan_presence_data[test_clan_mate].flags = combined_flags;
						friends_presence_data[test_friend].flags = combined_flags;
					}
				}
			}

			if (g_online_player_data_globals.friend_data != NULL)
			{
				friend_iterator.begin(g_online_player_data_globals.friend_data);
				while (friend_iterator.next())
				{
					s_online_menu_friend_datum *datum = friend_iterator.get_datum();
					if (!ONLINE_XUID_VALID(&datum->xuid))
					{
						continue;
					}

					if (online_users_are_identical(self_xuid, &datum->xuid, false))
					{
						SET_FLAG(datum->presence_flags, _online_presence_online_bit, true);
					}

					for (test_friend = 0; test_friend < friend_count; test_friend++)
					{
						if (online_users_are_identical(&datum->xuid, &friends_presence_data[test_friend].xuid, false))
						{
							datum->presence_flags |= (friends_presence_data[test_friend].flags & ~k_friends_list_presence_flags);
							if ((TEST_BIT(datum->presence_flags, _online_presence_received_friend_request_bit) || TEST_BIT(datum->presence_flags, _online_presence_sent_friend_request_bit)) &&
								!online_user_is_in_clan_list(&datum->xuid))
							{
								SET_FLAG(datum->presence_flags, _online_presence_online_bit, false);
								SET_FLAG(datum->presence_flags, _online_presence_voice_bit, false);
								SET_FLAG(datum->presence_flags, _online_presence_playing_bit, false);
								SET_FLAG(datum->presence_flags, _online_presence_joinable_bit, false);
							}
							break;
						}
					}
				}
			}

			if (g_online_player_data_globals.clan_member_data != NULL)
			{
				clan_iterator.begin(g_online_player_data_globals.clan_member_data);
				while (clan_iterator.next())
				{
					s_online_menu_clan_member_datum *clan_datum = clan_iterator.get_datum();
					if (!ONLINE_XUID_VALID(&clan_datum->xuid))
					{
						continue;
					}

					if (online_users_are_identical(self_xuid, &clan_datum->xuid, false))
					{
						SET_FLAG(clan_datum->presence_flags, _online_presence_online_bit, true);
					}

					for (test_clan_mate = 0; test_clan_mate < clan_member_count; test_clan_mate++)
					{
						if (online_users_are_identical(&clan_datum->xuid, &clan_presence_data[test_clan_mate].xuid, false))
						{
							clan_datum->presence_flags |= clan_presence_data[test_clan_mate].flags;
							csmemcpy(&clan_datum->session_id, &clan_presence_data[test_clan_mate].session_id, sizeof(clan_datum->session_id));
							clan_datum->title_id = clan_presence_data[test_clan_mate].title_id;
							clan_datum->state_data_size = (byte)MIN(clan_presence_data[test_clan_mate].state_data_size, sizeof(clan_datum->state_data));
							csmemcpy(clan_datum->state_data, clan_presence_data[test_clan_mate].state_data, clan_datum->state_data_size);

							if ((TEST_BIT(clan_datum->presence_flags, _online_presence_received_clan_request_bit) || TEST_BIT(clan_datum->presence_flags, _online_presence_sent_clan_request_bit)) &&
								!online_user_is_in_friends_list(&clan_datum->xuid))
							{
								SET_FLAG(clan_datum->presence_flags, _online_presence_online_bit, false);
								SET_FLAG(clan_datum->presence_flags, _online_presence_voice_bit, false);
								SET_FLAG(clan_datum->presence_flags, _online_presence_playing_bit, false);
								SET_FLAG(clan_datum->presence_flags, _online_presence_joinable_bit, false);
							}
							break;
						}
					}

					if (g_online_player_data_globals.friend_data != NULL)
					{
						friend_iterator.begin(g_online_player_data_globals.friend_data);
						while (friend_iterator.next())
						{
							s_online_menu_friend_datum *friend_datum = friend_iterator.get_datum();
							if (online_users_are_identical(&clan_datum->xuid, &friend_datum->xuid, false))
							{
								dword combined_flags = friend_datum->presence_flags | (clan_datum->presence_flags & ~k_friends_list_presence_flags);
								clan_datum->presence_flags = combined_flags;
								friend_datum->presence_flags = combined_flags;
								csmemcpy(&clan_datum->session_id, &friend_datum->session_id, sizeof(clan_datum->session_id));
								clan_datum->title_id = friend_datum->title_id;
								clan_datum->state_data_size = (byte)MIN(friend_datum->state_data_size, sizeof(clan_datum->state_data));
								csmemcpy(clan_datum->state_data, friend_datum->state_data, clan_datum->state_data_size);
							}
						}
					}
				}

				match_assert(THIS_FILE, 1363, g_online_player_data_globals.clan_member_display_order->count==g_online_player_data_globals.clan_member_data->count);
				online_menu_sort_clan_list();
			}
		}
		else if (status != _online_task_in_progress)
		{
			online_task_dispose(g_online_player_data_globals.presence_task_index);
			g_online_player_data_globals.presence_task_index = NONE;
		}
	}
}

static void update_individual_player_clan_properties()
{
	if (g_online_player_data_globals.friend_list_single_player_clan_search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.friend_list_single_player_clan_search_task);
		bool dispose_task = status ? true : false;

		switch (status)
		{
		case _online_task_partial_results_available:
		case _online_task_complete_success:
			{
				e_online_task_type task_type = online_task_get_type(g_online_player_data_globals.friend_list_single_player_clan_search_task);
				long count = k_maximum_player_clans;
				s_player_xuid_clan_xuid_mapping_data mapping;
				s_xuid clan_xuids[k_maximum_player_clans];

				match_assert(THIS_FILE, 1400, task_type==_online_task_clans_enumerate);
				online_clan_enumerate_for_user(g_online_player_data_globals.friend_list_single_player_clan_search_task, &count, clan_xuids);

				if (count > 0)
				{
					s_online_clan clan;
					s_clan_display_data display_data;

					online_clan_get_details(g_online_player_data_globals.friend_list_single_player_clan_search_task, &clan_xuids[0], &clan);
					mapping.player_xuid_userid = g_online_player_data_globals.current_friend_clan_lookup_xuid.userid;
					csmemcpy(&mapping.clan_xuid, &clan_xuids[0], sizeof(s_xuid));
					display_data.clan_xuid_userid = clan_xuids[0].userid;
					ustrnzcpy(display_data.clan_name, clan.data.name, k_maximum_clan_name_length);
					add_player_xuid_clan_xuid_mapping(&mapping);
					add_clan_display_data(&display_data);
				}

				if (g_online_player_data_globals.friend_data != NULL)
				{
					c_data_iterator<s_online_menu_friend_datum> iterator;
					s_online_menu_friend_datum *datum;
					iterator.begin(g_online_player_data_globals.friend_data);
					while (iterator.next())
					{
						datum = iterator.get_datum();
						if (ONLINE_XUID_VALID(&datum->xuid) &&
							online_users_are_identical(&g_online_player_data_globals.current_friend_clan_lookup_xuid, &datum->xuid, false))
						{
							break;
						}
					}

					if (iterator.next())
					{
						datum = iterator.get_datum();
						csmemcpy(&g_online_player_data_globals.current_friend_clan_lookup_xuid, &datum->xuid, sizeof(s_xuid));
					}
					else
					{
						csmemset(&g_online_player_data_globals.current_friend_clan_lookup_xuid, 0, sizeof(s_xuid));
					}
				}
			}
			break;
		}

		if (dispose_task)
		{
			online_task_dispose(g_online_player_data_globals.friend_list_single_player_clan_search_task);
			g_online_player_data_globals.friend_list_single_player_clan_search_task = NONE;
		}
	}

	if (g_online_player_data_globals.friend_list_single_player_clan_search_task == NONE &&
		g_online_player_data_globals.current_friend_clan_lookup_xuid.userid != 0)
	{
		g_online_player_data_globals.friend_list_single_player_clan_search_task = online_user_get_clans(
			g_online_player_data_globals.controller,
			&g_online_player_data_globals.current_friend_clan_lookup_xuid);
	}

	if (g_online_player_data_globals.clan_list_single_player_clan_search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.clan_list_single_player_clan_search_task);
		bool dispose_task = status ? true : false;

		switch (status)
		{
		case _online_task_partial_results_available:
		case _online_task_complete_success:
			{
				e_online_task_type task_type = online_task_get_type(g_online_player_data_globals.clan_list_single_player_clan_search_task);
				long count = k_maximum_player_clans;
				s_xuid clan_xuids[k_maximum_player_clans];
				c_data_iterator<s_online_menu_clan_member_datum> iterator;
				s_online_menu_clan_member_datum *datum;

				match_assert(THIS_FILE, 1493, task_type==_online_task_clans_enumerate);
				online_clan_enumerate_for_user(g_online_player_data_globals.clan_list_single_player_clan_search_task, &count, clan_xuids);

				if (count > 0)
				{
					s_online_clan clan;
					s_clan_display_data display_data;
					s_player_xuid_clan_xuid_mapping_data mapping;

					online_clan_get_details(g_online_player_data_globals.clan_list_single_player_clan_search_task, &clan_xuids[0], &clan);
					mapping.player_xuid_userid = g_online_player_data_globals.current_clanmate_clan_lookup_xuid.userid;
					csmemcpy(&mapping.clan_xuid, &clan_xuids[0], sizeof(s_xuid));
					display_data.clan_xuid_userid = clan_xuids[0].userid;
					ustrnzcpy(display_data.clan_name, clan.data.name, k_maximum_clan_name_length);
					add_player_xuid_clan_xuid_mapping(&mapping);
					add_clan_display_data(&display_data);
				}

				if (g_online_player_data_globals.clan_member_data != NULL)
				{
					iterator.begin(g_online_player_data_globals.clan_member_data);
					while (iterator.next())
					{
						datum = iterator.get_datum();
						if (ONLINE_XUID_VALID(&datum->xuid) &&
							online_users_are_identical(&g_online_player_data_globals.current_clanmate_clan_lookup_xuid, &datum->xuid, false))
						{
							break;
						}
					}

					if (iterator.next())
					{
						datum = iterator.get_datum();
						csmemcpy(&g_online_player_data_globals.current_clanmate_clan_lookup_xuid, &datum->xuid, sizeof(s_xuid));
					}
					else
					{
						csmemset(&g_online_player_data_globals.current_clanmate_clan_lookup_xuid, 0, sizeof(s_xuid));
					}
				}
			}
			break;
		}

		if (dispose_task)
		{
			online_task_dispose(g_online_player_data_globals.clan_list_single_player_clan_search_task);
			g_online_player_data_globals.clan_list_single_player_clan_search_task = NONE;
		}
	}

	if (g_online_player_data_globals.clan_list_single_player_clan_search_task == NONE &&
		g_online_player_data_globals.current_clanmate_clan_lookup_xuid.userid != 0)
	{
		g_online_player_data_globals.clan_list_single_player_clan_search_task = online_user_get_clans(
			g_online_player_data_globals.controller,
			&g_online_player_data_globals.current_clanmate_clan_lookup_xuid);
	}

	if (g_online_player_data_globals.recent_player_list_single_player_clan_search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_online_player_data_globals.recent_player_list_single_player_clan_search_task);
		bool dispose_task = status ? true : false;

		switch (status)
		{
		case _online_task_partial_results_available:
		case _online_task_complete_success:
			{
				e_online_task_type task_type = online_task_get_type(g_online_player_data_globals.recent_player_list_single_player_clan_search_task);
				s_xuid clan_xuids[k_maximum_player_clans];
				long clan_xuid_count = k_maximum_player_clans;
				s_cached_player_configuration configuration;
				bool done = false;

				match_assert(THIS_FILE, 1587, task_type==_online_task_clans_enumerate);
				online_clan_enumerate_for_user(g_online_player_data_globals.recent_player_list_single_player_clan_search_task, &clan_xuid_count, clan_xuids);

				if (clan_xuid_count > 0)
				{
					s_online_clan clan;
					s_clan_display_data display_data;
					s_player_xuid_clan_xuid_mapping_data mapping;

					online_clan_get_details(g_online_player_data_globals.recent_player_list_single_player_clan_search_task, &clan_xuids[0], &clan);
					mapping.player_xuid_userid = g_online_player_data_globals.current_recent_player_clan_lookup_xuid.userid;
					csmemcpy(&mapping.clan_xuid, &clan_xuids[0], sizeof(s_xuid));
					display_data.clan_xuid_userid = clan_xuids[0].userid;
					ustrnzcpy(display_data.clan_name, clan.data.name, k_maximum_clan_name_length);
					add_player_xuid_clan_xuid_mapping(&mapping);
					add_clan_display_data(&display_data);
				}

				c_recent_player_iterator iterator;
				iterator.begin();
				while (iterator.get_next_recent_player(&configuration))
				{
					s_xuid const *xuid = (s_xuid const *)&configuration.identifier;
					if (!online_xuid_is_team(xuid) &&
						!online_xuid_is_guest_account(xuid) &&
						online_users_are_identical(&g_online_player_data_globals.current_recent_player_clan_lookup_xuid, xuid, false))
					{
						break;
					}
				}

				while (iterator.get_next_recent_player(&configuration))
				{
					if (ONLINE_XUID_VALID((s_xuid const *)&configuration.identifier) &&
						!online_xuid_is_guest_account((s_xuid const *)&configuration.identifier) &&
						!online_xuid_is_team((s_xuid const *)&configuration.identifier) &&
						configuration.player_name[0] != L'\0')
					{
						csmemcpy(&g_online_player_data_globals.current_recent_player_clan_lookup_xuid, (s_xuid const *)&configuration.identifier, sizeof(s_xuid));
						done = true;
						break;
					}
				}

				if (!done)
				{
					csmemset(&g_online_player_data_globals.current_recent_player_clan_lookup_xuid, 0, sizeof(s_xuid));
				}
			}
			break;
		}

		if (dispose_task)
		{
			online_task_dispose(g_online_player_data_globals.recent_player_list_single_player_clan_search_task);
			g_online_player_data_globals.recent_player_list_single_player_clan_search_task = NONE;
		}
	}

	if (g_online_player_data_globals.recent_player_list_single_player_clan_search_task == NONE &&
		g_online_player_data_globals.current_recent_player_clan_lookup_xuid.userid != 0)
	{
		g_online_player_data_globals.recent_player_list_single_player_clan_search_task = online_user_get_clans(
			g_online_player_data_globals.controller,
			&g_online_player_data_globals.current_recent_player_clan_lookup_xuid);
	}
}

static void resubmit_presence_groups()
{
	if (g_online_player_data_globals.presence_task_index != NONE)
	{
		online_task_dispose(g_online_player_data_globals.presence_task_index);
	}

	match_assert(THIS_FILE, 1685, 0<=g_online_player_data_globals.controller && g_online_player_data_globals.controller<k_number_of_controllers);

	g_online_player_data_globals.presence_task_index = online_presence_task_initialize(g_online_player_data_globals.controller);
	if (g_online_player_data_globals.presence_task_index != NONE)
	{
		bool submit = false;
		online_presence_clear(g_online_player_data_globals.presence_task_index);

		if (g_online_player_data_globals.friend_data != NULL)
		{
			s_xuid friend_xuids[k_maximum_friend_entries];
			long count = 0;

			c_data_iterator<s_online_menu_friend_datum> iterator;
			iterator.begin(g_online_player_data_globals.friend_data);
			while (iterator.next() && count < NUMBEROF(friend_xuids))
			{
				s_online_menu_friend_datum *datum = iterator.get_datum();
				if (ONLINE_XUID_VALID(&datum->xuid))
				{
					csmemcpy(&friend_xuids[count], &datum->xuid, sizeof(s_xuid));
					count++;
				}
			}

			if (count > 0)
			{
				online_presence_add_group(g_online_player_data_globals.presence_task_index, k_presence_group_friends, count, friend_xuids);
				submit = true;
			}

			if (g_online_player_data_globals.current_friend_clan_lookup_xuid.userid == 0)
			{
				s_online_menu_friend_datum *first_valid = NULL;
				c_data_iterator<s_online_menu_friend_datum> lookup_iterator;
				lookup_iterator.begin(g_online_player_data_globals.friend_data);
				while (lookup_iterator.next())
				{
					first_valid = lookup_iterator.get_datum();
					if (ONLINE_XUID_VALID(&first_valid->xuid))
					{
						break;
					}
				}
				if (first_valid != NULL)
				{
					csmemcpy(&g_online_player_data_globals.current_friend_clan_lookup_xuid, &first_valid->xuid, sizeof(s_xuid));
				}
			}
		}

		if (g_online_player_data_globals.clan_member_data != NULL)
		{
			s_xuid clan_xuids[k_maximum_clan_entries];
			long clan_count = 0;

			c_data_iterator<s_online_menu_clan_member_datum> iterator;
			iterator.begin(g_online_player_data_globals.clan_member_data);
			while (iterator.next() && clan_count < NUMBEROF(clan_xuids))
			{
				s_online_menu_clan_member_datum *datum = iterator.get_datum();
				if (ONLINE_XUID_VALID(&datum->xuid))
				{
					csmemcpy(&clan_xuids[clan_count], &datum->xuid, sizeof(s_xuid));
					clan_count++;
				}
			}

			if (clan_count > 0)
			{
				online_presence_add_group(g_online_player_data_globals.presence_task_index, k_presence_group_clan, clan_count, clan_xuids);
				submit = true;
			}

			if (g_online_player_data_globals.current_clanmate_clan_lookup_xuid.userid == 0)
			{
				s_online_menu_clan_member_datum *first_valid = NULL;
				c_data_iterator<s_online_menu_clan_member_datum> lookup_iterator;
				lookup_iterator.begin(g_online_player_data_globals.clan_member_data);
				while (lookup_iterator.next())
				{
					first_valid = lookup_iterator.get_datum();
					if (ONLINE_XUID_VALID(&first_valid->xuid))
					{
						break;
					}
				}
				if (first_valid != NULL)
				{
					csmemcpy(&g_online_player_data_globals.current_clanmate_clan_lookup_xuid, &first_valid->xuid, sizeof(s_xuid));
				}
			}
		}

		if (submit)
		{
			online_presence_submit_task(g_online_player_data_globals.presence_task_index);
		}
	}
}

static void build_online_menu_clan_member_datum_from_online_clan_member(
	s_online_menu_clan_member_datum *datum,
	s_clan_member const *member,
	long index)
{
	datum->list_index = (short)index;
	csmemcpy(&datum->xuid, &member->xuid, sizeof(s_xuid));
	csstrnzcpy(datum->gamertag, member->gamertag, sizeof(datum->gamertag));
	datum->display_name[0] = L'\0';
	datum->presence_flags = 0;

	SET_FLAG(datum->presence_flags, _online_presence_received_clan_request_bit, online_clan_member_has_sent_recruitment_message(member));
	SET_FLAG(datum->presence_flags, _online_presence_sent_clan_request_bit, online_clan_member_is_recruit(member));

	datum->member_flags = member->flags;
	csmemset(&datum->session_id, 0, sizeof(datum->session_id));
	datum->title_id = 0;

	if (!get_player_clan_xuid(&datum->xuid, &datum->clan_xuid))
	{
		csmemset(&datum->clan_xuid, 0, sizeof(s_xuid));
	}

	datum->privilege_level = member->properties.privilege_level;
	datum->member_flags = member->flags;
}

static void add_magic_first_clan_list_item()
{
	long index;
	s_clan_list_item_datum *display_order;
	s_online_menu_clan_member_datum *datum;

	index = datum_new(g_online_player_data_globals.clan_member_data);
	datum = DATUM_GET(g_online_player_data_globals.clan_member_data, index, s_online_menu_clan_member_datum);
	display_order = DATUM_GET(g_online_player_data_globals.clan_member_display_order, datum_new(g_online_player_data_globals.clan_member_display_order), s_clan_list_item_datum);

	datum->xuid.userid = 0;
	datum->gamertag[0] = '\0';
	datum->display_name[0] = L'\0';
	display_order->clan_member_datum_index = index;
}

static long add_received_clan_invites(s_xuid *existing_member_xuids, long member_count)
{
	bool already_in_clan;
	long found = k_maximum_number_of_messages;
	long count = 0;

	match_assert(THIS_FILE, 1865, member_count==0 || existing_member_xuids!=NULL);

	s_message_summary messages[k_maximum_number_of_messages];
	online_received_messages_enumerate(g_online_player_data_globals.controller, messages, &found);

	for (long message_index = 0; message_index < found && count < k_maximum_received_clan_invites; message_index++)
	{
		if (online_message_is_clan_recruit(&messages[message_index]))
		{
			s_xuid const *sender_xuid = online_message_summary_get_sender_xuid(&messages[message_index]);
			already_in_clan = false;

			for (long member_index = 0; member_index < member_count; member_index++)
			{
				if (online_users_are_identical(sender_xuid, &existing_member_xuids[member_index], false))
				{
					already_in_clan = true;
				}
			}

			if (!already_in_clan && !online_user_is_in_clan_list(sender_xuid))
			{
				s_clan_list_item_datum *list_datum;
				long datum_index = datum_new(g_online_player_data_globals.clan_member_data);
				s_online_menu_clan_member_datum *clan_member = DATUM_GET(g_online_player_data_globals.clan_member_data, datum_index, s_online_menu_clan_member_datum);
				list_datum = DATUM_GET(g_online_player_data_globals.clan_member_display_order, datum_new(g_online_player_data_globals.clan_member_display_order), s_clan_list_item_datum);
				list_datum->clan_member_datum_index = datum_index;

				s_clan_member fake_member;
				csmemset(&fake_member, 0, sizeof(s_clan_member));
				csmemcpy(&fake_member.xuid, online_message_summary_get_sender_xuid(&messages[message_index]), sizeof(s_xuid));
				csstrnzcpy(fake_member.gamertag, online_message_summary_get_sender_gamertag(&messages[message_index]), sizeof(fake_member.gamertag));
				fake_member.flags = online_clan_build_magical_flags_for_someone_who_sent_us_a_clan_invite();

				build_online_menu_clan_member_datum_from_online_clan_member(clan_member, &fake_member, count);

				wchar_t clan_name[k_maximum_clan_name_length];
				if (get_clan_display_name(&clan_member->clan_xuid, clan_name))
				{
					c_static_wchar_string<256> format_string;
					wchar_t gamertag_wide[k_online_menu_display_name_buffer_length];
					ascii_string_to_wchar_string(clan_member->gamertag, gamertag_wide, k_online_menu_display_name_buffer_length);
					user_interface_global_string_get(_string_id_player_gamertag_clan_format_string, &format_string);
					usnzprintf(clan_member->display_name, k_online_menu_display_name_buffer_length, format_string.get_string(), gamertag_wide, clan_name);
				}
				else
				{
					ascii_string_to_wchar_string(clan_member->gamertag, clan_member->display_name, k_online_menu_display_name_buffer_length);
				}

				SET_FLAG(clan_member->presence_flags, _online_presence_received_clan_request_bit, true);
				count++;
			}
		}
	}

	return count;
}

static void add_player_xuid_clan_xuid_mapping(s_player_xuid_clan_xuid_mapping_data const *mapping)
{
	match_assert(THIS_FILE, 1947, mapping!=NULL);
	match_assert(THIS_FILE, 1948, mapping->player_xuid_userid!=0);
	match_assert(THIS_FILE, 1949, ONLINE_XUID_VALID(&mapping->clan_xuid));

	if (g_online_player_data_globals.player_xuid_clan_xuid_data != NULL)
	{
		s_xuid player_xuid;
		s_xuid existing_clan_xuid;
		player_xuid.userid = mapping->player_xuid_userid;
		player_xuid.user_flags = 0;

		bool exists = get_player_clan_xuid(&player_xuid, &existing_clan_xuid);
		if (!exists)
		{
			long datum_index = datum_new(g_online_player_data_globals.player_xuid_clan_xuid_data);
			if (datum_index != NONE)
			{
				s_player_xuid_clan_xuid_mapping_data *datum = DATUM_GET(g_online_player_data_globals.player_xuid_clan_xuid_data, datum_index, s_player_xuid_clan_xuid_mapping_data);
				datum->player_xuid_userid = mapping->player_xuid_userid;
				csmemcpy(&datum->clan_xuid, &mapping->clan_xuid, sizeof(s_xuid));
			}
		}
	}
}

static void add_clan_display_data(s_clan_display_data const *display_data)
{
	match_assert(THIS_FILE, 1981, display_data!=NULL);
	match_assert(THIS_FILE, 1982, display_data->clan_xuid_userid!=0);
	match_assert(THIS_FILE, 1983, display_data->clan_name[0]!=L'\0');

	if (g_online_player_data_globals.clan_display_data != NULL)
	{
		s_xuid clan_xuid;
		wchar_t existing_clan_name[k_maximum_clan_name_length];
		clan_xuid.userid = display_data->clan_xuid_userid;
		clan_xuid.user_flags = 0;

		bool exists = get_clan_display_name(&clan_xuid, existing_clan_name);
		if (!exists)
		{
			long datum_index = datum_new(g_online_player_data_globals.clan_display_data);
			if (datum_index != NONE)
			{
				s_clan_display_data *datum = DATUM_GET(g_online_player_data_globals.clan_display_data, datum_index, s_clan_display_data);
				datum->clan_xuid_userid = display_data->clan_xuid_userid;
				ustrnzcpy(datum->clan_name, display_data->clan_name, k_maximum_clan_name_length);
			}
		}
	}
}

static bool get_player_clan_xuid(s_xuid const *player_xuid, s_xuid *clan_xuid)
{
	bool result = false;

	if (player_xuid != NULL && ONLINE_XUID_VALID(player_xuid) && clan_xuid != NULL &&
		g_online_player_data_globals.player_xuid_clan_xuid_data != NULL)
	{
		s_player_xuid_clan_xuid_mapping_data *datum;
		c_data_iterator<s_player_xuid_clan_xuid_mapping_data> iterator;
		s_xuid test_xuid;
		iterator.begin(g_online_player_data_globals.player_xuid_clan_xuid_data);
		while (iterator.next())
		{
			datum = iterator.get_datum();
			test_xuid.userid = datum->player_xuid_userid;
			test_xuid.user_flags = 0;

			if (online_users_are_identical(player_xuid, &test_xuid, false))
			{
				csmemcpy(clan_xuid, &datum->clan_xuid, sizeof(s_xuid));
				result = true;
				break;
			}
		}
	}

	return result;
}

static bool get_clan_display_name(s_xuid const *clan_xuid, wchar_t clan_name[k_maximum_clan_name_length])
{
	bool result = false;

	if (clan_xuid != NULL && ONLINE_XUID_VALID(clan_xuid) &&
		g_online_player_data_globals.clan_display_data != NULL)
	{
		s_clan_display_data *datum;
		c_data_iterator<s_clan_display_data> iterator;
		s_xuid test_xuid;
		iterator.begin(g_online_player_data_globals.clan_display_data);
		while (iterator.next())
		{
			datum = iterator.get_datum();
			test_xuid.userid = datum->clan_xuid_userid;
			test_xuid.user_flags = 0;

			if (online_users_are_identical(clan_xuid, &test_xuid, false))
			{
				ustrnzcpy(clan_name, datum->clan_name, k_maximum_clan_name_length);
				result = true;
				break;
			}
		}
	}

	return result;
}

void online_menu_clan_member_privilege_level_to_string(e_game_clan_privilege_level privilege_level, c_static_wchar_string<256> *out_string)
{
	string_id id = _string_id_empty_string;

	switch (privilege_level)
	{
	case _game_clan_privilege_level_recruit:
		id = _string_id_peon;
		break;
	case _game_clan_privilege_level_member:
		id = _string_id_member;
		break;
	case _game_clan_privilege_level_staff:
		id = _string_id_administrator;
		break;
	case _game_clan_privilege_level_overlord:
		id = _string_id_superuser;
		break;
	}

	user_interface_global_string_get(id, out_string);
}
