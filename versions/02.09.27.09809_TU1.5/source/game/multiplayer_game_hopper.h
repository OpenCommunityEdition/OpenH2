#ifndef __MULTIPLAYER_GAME_HOPPER_H__
#define __MULTIPLAYER_GAME_HOPPER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "main/levels.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_statistics.h"
#include "text/unicode.h"

/* ---------- constants */

/* The hoppers come from the network configuration. */
enum e_network_game_hopper
{
	_network_game_hopper_none = NONE,
	k_network_game_hopper_count = 16
};

enum
{
	k_maximum_hoppers = 16,
	k_hopper_maximum_name_length = 16,
	k_hopper_description_length = 128,
	k_hopper_maximum_squad_size = 16
};

enum e_hopper_type
{
	_hopper_type_none = 0,
	_hopper_type_unranked_ffa,
	_hopper_type_ranked_ffa,
	_hopper_type_unranked_teams,
	_hopper_type_ranked_teams,
	_hopper_type_clan,
	k_hopper_type_count
};

enum e_hopper_status
{
	_hopper_status_none = 0,
	_hopper_status_ok,
	_hopper_status_missing_content,
	_hopper_status_invalid,
	k_hopper_status_count
};

/* ---------- forward declarations */

enum string_id;
struct s_game_variant;
struct s_game_variant_playlist;

/* ---------- types */

struct s_ffa_hopper_configuration
{
	long minimum_player_count;
	long maximum_player_count;
};

struct s_ranked_teams_hopper_configuration
{
	long team_count;
	long minimum_team_size;
	long maximum_team_size;
	long maximum_team_imbalance;
	long minimum_squad_size;
	long maximum_squad_size;
	bool enable_big_squad_restrictions;
	long minimum_big_squad_size;
	long maximum_big_squad_size;
	long maximum_big_squad_imbalance;
};

struct s_unranked_teams_hopper_configuration
{
	long team_count;
	long minimum_team_size;
	long maximum_team_size;
	bool balance_teams;
};

struct s_clan_hopper_configuration
{
	long team_count;
	long minimum_team_size;
	long maximum_team_size;
	long maximum_team_imbalance;
};

class c_hopper_configuration
{
public:
	long get_maximum_match_skill_level(long skill_level) const;
	long get_minimum_match_skill_level(long skill_level) const;
	void get_name(e_language language, wchar_t (&name)[k_hopper_maximum_name_length]) const;
	void get_description(e_language language, wchar_t (&description)[k_hopper_description_length]) const;
	s_leaderboard_identifier get_leaderboard_identifier(void) const;
	s_leaderboard_identifier get_weekly_leaderboard_identifier(void) const;
	s_leaderboard_identifier get_monthly_leaderboard_identifier(void) const;
	long get_give_up_timeout_msec(void) const;
	long get_game_start_timeout_msec(long player_count) const;
	e_bungienet_user get_bungienet_user_restriction_level(void) const;
	bool get_hopper_visible_for_non_bungienet_users(void) const;
	void set_bungienet_user_restriction(e_bungienet_user restriction_level, bool visible);
	e_hopper_status get_status(void) const;
	void set_status(e_hopper_status status);
	long get_minimum_squad_size(void) const;
	long get_maximum_squad_size(void) const;
	long get_minimum_player_count(void) const;
	long get_maximum_player_count(void) const;
	long get_minimum_team_size(void) const;
	long get_maximum_team_size(void) const;
	long get_maximum_big_squad_size(void) const;
	long get_minimum_big_squad_size(void) const;
	long get_maximum_big_squad_imbalance(void) const;
	long get_maximum_team_imbalance(void) const;
	long get_team_count(void) const;
	bool is_ranked(void) const;
	bool is_unranked(void) const;
	bool is_clan_based(void) const;
	bool is_team_based(void) const;
	bool is_big_squad_restrictions_enabled(void) const;
	bool is_ffa(void) const;
	bool is_valid(void) const;
	void build(e_network_game_hopper hopper);

private:
	bool is_universal_valid(void) const;
	bool is_ffa_valid(void) const;
	bool is_ranked_teams_valid(void) const;
	bool is_unranked_teams_valid(void) const;
	bool is_clan_valid(void) const;
	void build_universal(long unicode_string_list_index, e_hopper_type hopper_type, s_leaderboard_identifier leaderboard_identifier, string_id name, string_id description, long maximum_game_start_timeout_msec, long *game_start_timeouts, long give_up_timeout_msec);
	void build_ffa_game_start_timeouts(long minimum_player_count, long maximum_player_count, long maximum_game_start_timeout_msec, long *game_start_timeouts);
	void build_team_game_start_timeouts(long team_count, long minimum_team_size, long maximum_team_size, long maximum_game_start_timeout_msec, long *game_start_timeouts);
	void build_ranked_teams(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_ranked_teams_hopper_configuration const *ranked_teams_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec);
	void build_unranked_teams(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_unranked_teams_hopper_configuration const *unranked_teams_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec);
	void build_ffa(long unicode_string_list_index, bool ranked, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_ffa_hopper_configuration const *ffa_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec);
	void build_clan(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_clan_hopper_configuration const *clan_configuration, long give_up_timeout_msec);

	e_hopper_type m_hopper_type;
	e_hopper_status m_status;
	s_leaderboard_identifier m_leaderboard_identifier;
	utf8 m_name[k_language_count][k_hopper_maximum_name_length];
	utf8 m_description[k_language_count][k_hopper_description_length];
	char m_maximum_match_skill_levels[k_maximum_player_skill_level + 1];
	long m_give_up_timeout_msec;
	long m_maximum_game_start_timeout_msec;
	long m_game_start_timeouts[k_maximum_players];
	e_bungienet_user m_bungienet_user_restriction_level;
	bool m_hopper_visible_for_non_bungienet_users;
	union
	{
		s_ffa_hopper_configuration m_ffa;
		s_ranked_teams_hopper_configuration m_ranked_teams;
		s_unranked_teams_hopper_configuration m_unranked_teams;
		s_clan_hopper_configuration m_clan;
	};
};

/* ---------- prototypes */

c_hopper_configuration const *multiplayer_game_hoppers_get_hopper_configuration(e_network_game_hopper hopper);
e_hopper_status multiplayer_game_hopper_get_status(e_network_game_hopper hopper);
char const *multiplayer_game_hopper_get_status_string(e_hopper_status status);
bool multiplayer_game_hopper_is_valid(e_network_game_hopper hopper_identifier);
bool multiplayer_game_hopper_is_hopper_playable(e_network_game_hopper hopper, long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level);
long multiplayer_game_hopper_playable_hopper_count(long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level);
e_network_game_hopper multiplayer_game_hopper_pick_random_hopper(long squad_player_count, bool squad_is_clan_based, long squad_minimum_skill_level, long squad_maximum_skill_level);
long multiplayer_game_hopper_get_game_count(e_network_game_hopper hopper);
bool multiplayer_game_hopper_retrieve_game(e_network_game_hopper hopper, long game_index, e_map_id *out_map_id, s_game_variant *out_game_variant, long *out_preference);
bool multiplayer_game_hopper_pick_game(e_network_game_hopper hopper, e_map_id *out_map_id, s_game_variant *out_game_variant);
bool multiplayer_game_hopper_load_from_disk(e_network_game_hopper hopper, s_game_variant_playlist *playlist);
bool multiplayer_game_hopper_get_missing_map(e_network_game_hopper hopper, e_map_id *first_missing_map);
bool multiplayer_game_hopper_map_is_default(e_map_id map_id);
bool multiplayer_game_hopper_map_is_downloadable(e_map_id map_id);
wchar_t const *multiplayer_game_hopper_get_missing_map_message(bool missing_map_locally, bool downloadable);
void multiplayer_game_hopper_adjust_variant(s_game_variant *in_out_variant);
void multiplayer_game_build_default_playlist(e_network_game_hopper hopper, s_game_variant_playlist *playlist);

#endif // __MULTIPLAYER_GAME_HOPPER_H__
