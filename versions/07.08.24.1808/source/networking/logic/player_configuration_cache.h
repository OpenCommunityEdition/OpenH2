#ifndef __PLAYER_CONFIGURATION_CACHE_H__
#define __PLAYER_CONFIGURATION_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "networking/online/online.h"
#include "objects/object_constants.h"
#include "saved_games/player_profile.h"

/* ---------- forward declarations */

struct s_network_leaderboard_string;
struct s_network_session_player;
struct s_online_stat;
struct s_online_stat_spec;
struct s_xuid;

/* ---------- types */

/* What the leaderboard for player configurations holds: three long statistics. */
struct s_online_player_configuration_leaderboard_data
{
	c_player_color_index change_color_index[k_object_change_color_count];
	c_player_character_type player_character_type;
	s_emblem_info emblem_info;
	byte unknown9;
	char skill_level_overall;
	byte unknownB;
};

struct s_cached_player_configuration
{
	s_player_identifier identifier;
	wchar_t player_name[k_maximum_player_profile_name_length];
	s_online_player_configuration_leaderboard_data leaderboard_data;
};

/* Goes through the players this Xbox met lately, the latest first. */
class c_recent_player_iterator
{
public:
	c_recent_player_iterator()
	{
		m_current_index = NONE;
	}

	~c_recent_player_iterator()
	{
	}

	void begin();
	bool get_next_recent_player(s_cached_player_configuration *player_data);

private:
	long m_current_index;
};

/* ---------- prototypes */

inline bool online_xuid_is_team(s_xuid const *xuid);
void player_configuration_cache_get_player_data(s_player_identifier const *identifier, s_cached_player_configuration *configuration);
void player_configuration_cache_fill_appearance_data(s_player_appearance *player_appearance, s_cached_player_configuration const *player_data);
void player_configuration_cache_update_recent_player(s_network_session_player const *player);
void player_configuration_cache_add_download_requests(long available_spec_slots, s_online_stat_spec *specs, long available_stat_slots, s_online_stat *stats, long available_stat_strings, s_network_leaderboard_string *stat_strings, long *specs_used, long *stats_used, long *stat_strings_used);
void player_configuration_cache_add_upload_requests(long available_spec_slots, s_online_stat_spec *specs, long available_stat_slots, s_online_stat *stats, long available_stat_strings, s_network_leaderboard_string *stat_strings, long *specs_used, long *stats_used, long *stat_strings_used);
void player_configuration_cache_process_downloaded_stats(long spec_count, s_online_stat_spec *specs);
void player_configuration_cache_process_uploaded_stats(long spec_count, s_online_stat_spec *specs);
void player_configuration_cache_update_local_player(s_player_identifier const *identifier, s_player_configuration const *configuration);
void player_configuration_cache_initialize(void);
void player_configuration_cache_update(void);

/* ---------- inline functions */

inline bool online_xuid_is_valid(s_xuid const *xuid)
{
	return XUID_VALID(*xuid);
}

inline bool online_xuid_is_team(s_xuid const *xuid)
{
	return (xuid->userid >> 48) == 0xfefe;
}

#endif // __PLAYER_CONFIGURATION_CACHE_H__
