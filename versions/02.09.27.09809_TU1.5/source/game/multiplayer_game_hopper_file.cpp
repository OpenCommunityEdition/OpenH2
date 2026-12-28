/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/multiplayer_game_hopper_verification.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_group.h"
#include "main/levels.h"
#include "memory/data_compress.h"
#include "memory/static_arrays.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_cheater.h"
#include "networking/online/online_statistics.h"
#include "saved_games/playlist.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"
#include "text/unicode.h"

#ifndef ASSERTS_ENABLED
#error The TU 1.5 Debug storage callback requires fatal buffer assertions.
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\multiplayer_game_hopper_file.cpp"

enum
{
	k_hopper_timeout_never = 0x7fffffff,
	k_download_buffer_max_size = 0x20000
};

/* ---------- prototypes */

void multiplayer_game_hopper_file_build_default(s_multiplayer_game_config *config_file);
static bool write_hopper_configuration_to_utility_drive(s_multiplayer_game_config *config_file);
static void build_hopper_file_reference(s_file_reference *file_reference);
static bool game_hopper_file_build_local_file(c_network_storage_item_interface *interface_item);
bool multiplayer_game_hopper_file_read_hopper_configuration(e_network_game_hopper hopper_index, c_hopper_configuration *hopper_configuration);
void multiplayer_game_hopper_file_calculate_hopper_status_for_all_hoppers(void);

/* ---------- globals */

char const *k_xbox_hopper_filename = "multiplayer_hopper.dat";
char const *k_multiplayer_hopper_unicode_string_list = "multiplayer\\matchmaking_hopper_descriptions";

s_network_storage_item_definition g_multiplayer_hopper_file_definition =
{
	_online_storage_location_title,
	L"multiplayer_hopper.dat",
	4,
	NULL,
	NULL,
	NULL,
	game_hopper_file_build_local_file
};

bool disable_network_hopper_download = false;

static c_network_storage_item_interface g_multiplayer_hopper_file_interface(
	&g_multiplayer_hopper_file_definition,
	k_download_buffer_max_size,
	k_data_decompression_scratch_size + sizeof(s_multiplayer_game_config));
static c_hopper_configuration g_hopper_configurations[k_maximum_hoppers] = {};

/* ---------- code */

long c_hopper_configuration::get_maximum_match_skill_level(long skill_level) const
{
	match_assert(THIS_FILE, 112, is_valid());
	match_assert(THIS_FILE, 113, skill_level>=0&&skill_level<=k_maximum_player_skill_level);

	long maximum_match_skill_level = m_maximum_match_skill_levels[skill_level];

	match_assert(THIS_FILE, 116, maximum_match_skill_level>=skill_level&&maximum_match_skill_level<=k_maximum_player_skill_level);

	return maximum_match_skill_level;
}

long c_hopper_configuration::get_minimum_match_skill_level(long skill_level) const
{
	long minimum_match_skill_level = skill_level;

	match_assert(THIS_FILE, 126, is_valid());
	match_assert(THIS_FILE, 127, skill_level>=0&&skill_level<=k_maximum_player_skill_level);

	while (minimum_match_skill_level > 0 && get_maximum_match_skill_level(minimum_match_skill_level - 1) >= skill_level)
	{
		minimum_match_skill_level--;
	}

	match_assert(THIS_FILE, 135, minimum_match_skill_level<=skill_level&&minimum_match_skill_level>=0);

	return minimum_match_skill_level;
}

void c_hopper_configuration::get_name(e_language language, wchar_t (&name)[k_hopper_maximum_name_length]) const
{
	match_assert(THIS_FILE, 144, is_valid());
	match_assert(THIS_FILE, 145, language>=0&&language<k_language_count);

	utf8_string_to_wchar_string(m_name[language], name, k_hopper_maximum_name_length);
}

void c_hopper_configuration::get_description(e_language language, wchar_t (&description)[k_hopper_description_length]) const
{
	match_assert(THIS_FILE, 155, is_valid());
	match_assert(THIS_FILE, 156, language>=0&&language<k_language_count);

	utf8_string_to_wchar_string(m_description[language], description, k_hopper_description_length);
}

s_leaderboard_identifier c_hopper_configuration::get_leaderboard_identifier(void) const
{
	return m_leaderboard_identifier;
}

s_leaderboard_identifier c_hopper_configuration::get_weekly_leaderboard_identifier(void) const
{
	s_leaderboard_identifier weekly_leaderboard_identifier;
	weekly_leaderboard_identifier.value = get_leaderboard_identifier().value + 32;
	return weekly_leaderboard_identifier;
}

s_leaderboard_identifier c_hopper_configuration::get_monthly_leaderboard_identifier(void) const
{
	s_leaderboard_identifier monthly_leaderboard_identifier;
	monthly_leaderboard_identifier.value = get_leaderboard_identifier().value + 64;
	return monthly_leaderboard_identifier;
}

long c_hopper_configuration::get_give_up_timeout_msec(void) const
{
	match_assert(THIS_FILE, 191, is_valid());

	return m_give_up_timeout_msec;
}

long c_hopper_configuration::get_game_start_timeout_msec(long player_count) const
{
	long maximum_player_count = get_maximum_player_count();
	long minimum_player_count = get_minimum_player_count();
	long timeout;

	match_assert(THIS_FILE, 203, is_valid());

	if (player_count < minimum_player_count || player_count > maximum_player_count)
	{
		timeout = k_hopper_timeout_never;
	}
	else if (player_count == maximum_player_count)
	{
		timeout = 0;
	}
	else
	{
		match_assert(THIS_FILE, 215, player_count>0);

		timeout = m_game_start_timeouts[player_count - 1];
	}

	return timeout;
}

e_bungienet_user c_hopper_configuration::get_bungienet_user_restriction_level(void) const
{
	return m_bungienet_user_restriction_level;
}

bool c_hopper_configuration::get_hopper_visible_for_non_bungienet_users(void) const
{
	return m_hopper_visible_for_non_bungienet_users;
}

void c_hopper_configuration::set_bungienet_user_restriction(e_bungienet_user restriction_level, bool visible)
{
	m_bungienet_user_restriction_level = restriction_level;
	m_hopper_visible_for_non_bungienet_users = visible;
}

e_hopper_status c_hopper_configuration::get_status(void) const
{
	e_hopper_status status;

	if (is_valid())
	{
		status = m_status;
	}
	else
	{
		status = _hopper_status_invalid;
	}

	return status;
}

void c_hopper_configuration::set_status(e_hopper_status status)
{
	match_assert(THIS_FILE, 254, is_valid());
	match_assert(THIS_FILE, 255, status>=0&&status<k_hopper_status_count);

	m_status = status;
}

long c_hopper_configuration::get_minimum_squad_size(void) const
{
	long minimum_squad_size = 0;

	match_assert(THIS_FILE, 265, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
	case _hopper_type_unranked_teams:
		minimum_squad_size = 1;
		break;
	case _hopper_type_ranked_teams:
		minimum_squad_size = m_ranked_teams.minimum_squad_size;
		break;
	case _hopper_type_clan:
		minimum_squad_size = m_clan.minimum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 284);
	}

	return minimum_squad_size;
}

long c_hopper_configuration::get_maximum_squad_size(void) const
{
	long maximum_squad_size = 0;

	match_assert(THIS_FILE, 295, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_ranked_ffa:
		maximum_squad_size = 1;
		break;
	case _hopper_type_unranked_ffa:
	case _hopper_type_unranked_teams:
		maximum_squad_size = get_maximum_player_count();
		break;
	case _hopper_type_ranked_teams:
		maximum_squad_size = m_ranked_teams.maximum_squad_size;
		break;
	case _hopper_type_clan:
		maximum_squad_size = m_clan.maximum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 317);
	}

	return maximum_squad_size;
}

long c_hopper_configuration::get_minimum_player_count(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 328, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		players = m_ffa.minimum_player_count;
		break;
	case _hopper_type_unranked_teams:
		players = m_unranked_teams.team_count * m_unranked_teams.minimum_team_size;
		break;
	case _hopper_type_ranked_teams:
		players = m_ranked_teams.team_count * m_ranked_teams.minimum_team_size;
		break;
	case _hopper_type_clan:
		players = m_clan.team_count * m_clan.minimum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 350);
	}

	return players;
}

long c_hopper_configuration::get_maximum_player_count(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 361, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		players = m_ffa.maximum_player_count;
		break;
	case _hopper_type_unranked_teams:
		players = m_unranked_teams.team_count * m_unranked_teams.maximum_team_size;
		break;
	case _hopper_type_ranked_teams:
		players = m_ranked_teams.team_count * m_ranked_teams.maximum_team_size;
		break;
	case _hopper_type_clan:
		players = m_clan.team_count * m_clan.maximum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 383);
	}

	return players;
}

long c_hopper_configuration::get_minimum_team_size(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 394, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		players = 1;
		break;
	case _hopper_type_unranked_teams:
		players = m_unranked_teams.minimum_team_size;
		break;
	case _hopper_type_ranked_teams:
		players = m_ranked_teams.minimum_team_size;
		break;
	case _hopper_type_clan:
		players = m_clan.minimum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 416);
	}

	return players;
}

long c_hopper_configuration::get_maximum_team_size(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 427, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		players = 1;
		break;
	case _hopper_type_unranked_teams:
		players = m_unranked_teams.maximum_team_size;
		break;
	case _hopper_type_ranked_teams:
		players = m_ranked_teams.maximum_team_size;
		break;
	case _hopper_type_clan:
		players = m_clan.maximum_team_size;
		break;
	default:
		match_unreachable(THIS_FILE, 449);
	}

	return players;
}

long c_hopper_configuration::get_maximum_big_squad_size(void) const
{
	long maximum_big_squad_size = 0;

	match_assert(THIS_FILE, 460, is_valid());

	if (m_hopper_type == _hopper_type_clan)
	{
		maximum_big_squad_size = m_clan.maximum_team_size;
	}
	else if (m_hopper_type == _hopper_type_ranked_teams && m_ranked_teams.enable_big_squad_restrictions)
	{
		maximum_big_squad_size = m_ranked_teams.maximum_big_squad_size;
	}

	return maximum_big_squad_size;
}

long c_hopper_configuration::get_minimum_big_squad_size(void) const
{
	long minimum_big_squad_size = 0;

	match_assert(THIS_FILE, 480, is_valid());

	if (m_hopper_type == _hopper_type_clan)
	{
		minimum_big_squad_size = m_clan.minimum_team_size;
	}
	else if (m_hopper_type == _hopper_type_ranked_teams && m_ranked_teams.enable_big_squad_restrictions)
	{
		minimum_big_squad_size = m_ranked_teams.minimum_big_squad_size;
	}

	return minimum_big_squad_size;
}

long c_hopper_configuration::get_maximum_big_squad_imbalance(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 500, is_valid());

	if (m_hopper_type == _hopper_type_clan)
	{
		players = m_clan.maximum_team_imbalance;
	}
	else if (m_hopper_type == _hopper_type_ranked_teams && m_ranked_teams.enable_big_squad_restrictions)
	{
		players = m_ranked_teams.maximum_big_squad_imbalance;
	}

	return players;
}

long c_hopper_configuration::get_maximum_team_imbalance(void) const
{
	long players = 0;

	match_assert(THIS_FILE, 520, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		break;
	case _hopper_type_unranked_teams:
		if (m_unranked_teams.balance_teams)
		{
			players = 1;
		}
		break;
	case _hopper_type_ranked_teams:
		players = m_ranked_teams.maximum_team_imbalance;
		break;
	case _hopper_type_clan:
		players = m_clan.maximum_team_imbalance;
		break;
	default:
		match_unreachable(THIS_FILE, 544);
	}

	return players;
}

long c_hopper_configuration::get_team_count(void) const
{
	long teams = NONE;

	match_assert(THIS_FILE, 555, is_valid());

	switch (m_hopper_type)
	{
	case _hopper_type_unranked_ffa:
	case _hopper_type_ranked_ffa:
		break;
	case _hopper_type_unranked_teams:
		teams = m_unranked_teams.team_count;
		break;
	case _hopper_type_ranked_teams:
		teams = m_ranked_teams.team_count;
		break;
	case _hopper_type_clan:
		teams = m_clan.team_count;
		break;
	default:
		match_unreachable(THIS_FILE, 576);
	}

	return teams;
}

bool c_hopper_configuration::is_ranked(void) const
{
	match_assert(THIS_FILE, 585, is_valid());

	return m_hopper_type == _hopper_type_clan || m_hopper_type == _hopper_type_ranked_ffa || m_hopper_type == _hopper_type_ranked_teams;
}

bool c_hopper_configuration::is_unranked(void) const
{
	match_assert(THIS_FILE, 595, is_valid());

	return m_hopper_type == _hopper_type_unranked_ffa || m_hopper_type == _hopper_type_unranked_teams;
}

bool c_hopper_configuration::is_clan_based(void) const
{
	match_assert(THIS_FILE, 604, is_valid());

	return m_hopper_type == _hopper_type_clan;
}

bool c_hopper_configuration::is_team_based(void) const
{
	match_assert(THIS_FILE, 612, is_valid());

	return m_hopper_type == _hopper_type_clan || m_hopper_type == _hopper_type_unranked_teams || m_hopper_type == _hopper_type_ranked_teams;
}

bool c_hopper_configuration::is_big_squad_restrictions_enabled(void) const
{
	match_assert(THIS_FILE, 622, is_valid());

	return (m_hopper_type == _hopper_type_ranked_teams && m_ranked_teams.enable_big_squad_restrictions) || m_hopper_type == _hopper_type_clan;
}

bool c_hopper_configuration::is_ffa(void) const
{
	bool ffa = false;
	match_assert(THIS_FILE, 634, is_valid());

	if (m_hopper_type == _hopper_type_unranked_ffa || m_hopper_type == _hopper_type_ranked_ffa)
	{
		ffa = true;
	}
	return ffa;
}

bool c_hopper_configuration::is_valid(void) const
{
	bool valid = true;

	valid = valid && is_universal_valid();

	if (valid)
	{
		switch (m_hopper_type)
		{
		case _hopper_type_unranked_ffa:
		case _hopper_type_ranked_ffa:
			valid = valid && is_ffa_valid();
			break;
		case _hopper_type_ranked_teams:
			valid = valid && is_ranked_teams_valid();
			break;
		case _hopper_type_unranked_teams:
			valid = valid && is_unranked_teams_valid();
			break;
		case _hopper_type_clan:
			valid = valid && is_clan_valid();
			break;
		default:
			match_unreachable(THIS_FILE, 674);
		}
	}

	return valid;
}

bool c_hopper_configuration::is_universal_valid(void) const
{
	bool valid = true;

	valid = valid && (m_hopper_type == _hopper_type_ranked_ffa || m_hopper_type == _hopper_type_unranked_ffa || m_hopper_type == _hopper_type_ranked_teams || m_hopper_type == _hopper_type_unranked_teams || m_hopper_type == _hopper_type_clan);
	valid = valid && m_status >= 0 && m_status < k_hopper_status_count;

	long const k_maximum_leaderboard_identifier = 100;
	valid = valid && m_leaderboard_identifier.value > 0 && m_leaderboard_identifier.value <= k_maximum_leaderboard_identifier;

	for (long skill_level = 0; skill_level < NUMBEROF(m_maximum_match_skill_levels); skill_level++)
	{
		valid = valid && m_maximum_match_skill_levels[skill_level] >= skill_level && m_maximum_match_skill_levels[skill_level] <= k_maximum_player_skill_level;
	}

	return valid;
}

bool c_hopper_configuration::is_ffa_valid(void) const
{
	bool valid = true;

	valid = valid && m_ffa.minimum_player_count >= 1;
	valid = valid && m_ffa.maximum_player_count <= k_maximum_players;
	valid = valid && m_ffa.minimum_player_count <= m_ffa.maximum_player_count;

	return valid;
}

bool c_hopper_configuration::is_ranked_teams_valid(void) const
{
	bool valid = true;

	valid = valid && m_ranked_teams.team_count > 1 && m_ranked_teams.team_count <= k_maximum_players;
	valid = valid && m_ranked_teams.minimum_team_size > 1;
	valid = valid && m_ranked_teams.maximum_team_size <= k_maximum_players / m_ranked_teams.team_count;
	valid = valid && m_ranked_teams.minimum_team_size <= m_ranked_teams.maximum_team_size;
	valid = valid && m_ranked_teams.minimum_squad_size > 0;
	valid = valid && m_ranked_teams.maximum_squad_size <= m_ranked_teams.maximum_team_size;
	valid = valid && m_ranked_teams.minimum_squad_size <= m_ranked_teams.maximum_squad_size;
	valid = valid && m_ranked_teams.maximum_team_imbalance >= 0 && m_ranked_teams.maximum_team_imbalance <= m_ranked_teams.maximum_team_size - m_ranked_teams.minimum_team_size;

	return valid;
}

bool c_hopper_configuration::is_unranked_teams_valid(void) const
{
	bool valid = true;

	valid = valid && m_unranked_teams.team_count > 1 && m_unranked_teams.team_count <= k_maximum_players;
	valid = valid && m_unranked_teams.minimum_team_size >= 1;
	valid = valid && m_unranked_teams.maximum_team_size <= k_maximum_players / m_unranked_teams.team_count;
	valid = valid && m_unranked_teams.minimum_team_size <= m_unranked_teams.maximum_team_size;

	return valid;
}

bool c_hopper_configuration::is_clan_valid(void) const
{
	bool valid = true;

	valid = valid && m_clan.team_count > 1 && m_clan.team_count <= k_maximum_players;
	valid = valid && m_clan.minimum_team_size >= 1;
	valid = valid && m_clan.maximum_team_size <= k_maximum_players / m_clan.team_count;
	valid = valid && m_clan.minimum_team_size <= m_clan.maximum_team_size;

	return valid;
}

void c_hopper_configuration::build_universal(long unicode_string_list_index, e_hopper_type hopper_type, s_leaderboard_identifier leaderboard_identifier, string_id name, string_id description, long maximum_game_start_timeout_msec, long *game_start_timeouts, long give_up_timeout_msec)
{
	c_static_wchar_string<256> buffer;

	m_hopper_type = hopper_type;
	m_status = _hopper_status_none;
	m_leaderboard_identifier = leaderboard_identifier;

	if (unicode_string_list_index != NONE)
	{
		for (long language = 0; language < k_language_count; language++)
		{
			string_list_get_normal_string_by_language(unicode_string_list_index, name, (e_language)language, &buffer);
			wchar_string_to_utf8_string(buffer.get_string(), m_name[language], k_hopper_maximum_name_length);
		}

		for (long language = 0; language < k_language_count; language++)
		{
			string_list_get_normal_string_by_language(unicode_string_list_index, description, (e_language)language, &buffer);
			wchar_string_to_utf8_string(buffer.get_string(), m_description[language], k_hopper_description_length);
		}
	}

	char *maximum_match_skill_levels = m_maximum_match_skill_levels;

	for (long skill_level = 0; skill_level <= 5; skill_level++)
	{
		maximum_match_skill_levels[skill_level] = 10;
	}

	for (long skill_level = 6; skill_level <= 15; skill_level++)
	{
		long maximum_match_skill_level = skill_level + 6;
		m_maximum_match_skill_levels[skill_level] = (char)PIN(maximum_match_skill_level, skill_level, k_maximum_player_skill_level);
	}

	for (long skill_level = 16; skill_level <= 25; skill_level++)
	{
		long maximum_match_skill_level = skill_level + 7;
		m_maximum_match_skill_levels[skill_level] = (char)PIN(maximum_match_skill_level, skill_level, k_maximum_player_skill_level);
	}

	for (long skill_level = 26; skill_level <= 28; skill_level++)
	{
		long maximum_match_skill_level = skill_level + 8;
		m_maximum_match_skill_levels[skill_level] = (char)PIN(maximum_match_skill_level, skill_level, k_maximum_player_skill_level);
	}

	maximum_match_skill_levels[29] = 38;
	maximum_match_skill_levels[30] = 40;
	maximum_match_skill_levels[31] = 42;
	maximum_match_skill_levels[32] = 44;
	maximum_match_skill_levels[33] = 46;
	maximum_match_skill_levels[34] = 48;

	for (long skill_level = 35; skill_level <= k_maximum_player_skill_level; skill_level++)
	{
		long maximum_match_skill_level = skill_level + 15;
		m_maximum_match_skill_levels[skill_level] = (char)PIN(maximum_match_skill_level, skill_level, k_maximum_player_skill_level);
	}

	m_give_up_timeout_msec = give_up_timeout_msec;
	m_maximum_game_start_timeout_msec = maximum_game_start_timeout_msec;

	for (unsigned long player_count = 1; player_count <= NUMBEROF(m_game_start_timeouts); player_count++)
	{
		long timeout = game_start_timeouts[player_count - 1];

		match_assert(THIS_FILE, 875, timeout==k_hopper_timeout_never||(timeout>=0&&timeout<=maximum_game_start_timeout_msec));

		m_game_start_timeouts[player_count - 1] = timeout;
	}
}

void c_hopper_configuration::build_ffa_game_start_timeouts(long minimum_player_count, long maximum_player_count, long maximum_game_start_timeout_msec, long *game_start_timeouts)
{
	long timeout_msec;

	for (long player_count = 1; player_count <= k_maximum_players; player_count++)
	{
		if (player_count < minimum_player_count || player_count > maximum_player_count)
		{
			timeout_msec = k_hopper_timeout_never;
		}
		else if (player_count == maximum_player_count)
		{
			timeout_msec = 0;
		}
		else
		{
			match_assert(THIS_FILE, 901, maximum_player_count>minimum_player_count);

			timeout_msec = (maximum_player_count - player_count) * maximum_game_start_timeout_msec / (maximum_player_count - minimum_player_count);
		}

		match_assert(THIS_FILE, 906, timeout_msec==k_hopper_timeout_never||(timeout_msec>=0&&timeout_msec<=maximum_game_start_timeout_msec));

		game_start_timeouts[player_count - 1] = timeout_msec;
	}
}

void c_hopper_configuration::build_team_game_start_timeouts(long team_count, long minimum_team_size, long maximum_team_size, long maximum_game_start_timeout_msec, long *game_start_timeouts)
{
	long maximum_player_count = team_count * maximum_team_size;
	long minimum_player_count = team_count * minimum_team_size;

	match_assert(THIS_FILE, 922, team_count>0);

	for (long player_count = 1; player_count <= k_maximum_players; player_count++)
	{
		long timeout_msec;

		if (player_count < minimum_player_count || player_count > maximum_player_count)
		{
			timeout_msec = k_hopper_timeout_never;
		}
		else if (player_count == maximum_player_count)
		{
			timeout_msec = 0;
		}
		else
		{
			long smallest_team_size = player_count / team_count;

			match_assert(THIS_FILE, 940, maximum_player_count>minimum_player_count);
			match_assert(THIS_FILE, 941, smallest_team_size>=minimum_team_size&&smallest_team_size<=maximum_team_size);

			timeout_msec = (maximum_team_size - smallest_team_size) * maximum_game_start_timeout_msec / (maximum_team_size - minimum_team_size);
		}

		match_assert(THIS_FILE, 946, timeout_msec==k_hopper_timeout_never||(timeout_msec>=0&&timeout_msec<=maximum_game_start_timeout_msec));

		game_start_timeouts[player_count - 1] = timeout_msec;
	}
}

void c_hopper_configuration::build_ranked_teams(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_ranked_teams_hopper_configuration const *ranked_teams_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec)
{
	long game_start_timeouts[k_maximum_players];

	build_team_game_start_timeouts(ranked_teams_configuration->team_count, ranked_teams_configuration->minimum_team_size, ranked_teams_configuration->maximum_team_size, maximum_game_start_timeout_msec, game_start_timeouts);
	build_universal(unicode_string_list_index, _hopper_type_ranked_teams, leaderboard_identifier, name, description, maximum_game_start_timeout_msec, game_start_timeouts, give_up_timeout_msec);
	m_ranked_teams = *ranked_teams_configuration;

	match_assert(THIS_FILE, 976, is_valid());
}

void c_hopper_configuration::build_unranked_teams(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_unranked_teams_hopper_configuration const *unranked_teams_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec)
{
	long game_start_timeouts[k_maximum_players];

	build_team_game_start_timeouts(unranked_teams_configuration->team_count, unranked_teams_configuration->minimum_team_size, unranked_teams_configuration->maximum_team_size, maximum_game_start_timeout_msec, game_start_timeouts);
	build_universal(unicode_string_list_index, _hopper_type_unranked_teams, leaderboard_identifier, name, description, maximum_game_start_timeout_msec, game_start_timeouts, give_up_timeout_msec);
	m_unranked_teams = *unranked_teams_configuration;

	match_assert(THIS_FILE, 1002, is_valid());
}

void c_hopper_configuration::build_ffa(long unicode_string_list_index, bool ranked, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_ffa_hopper_configuration const *ffa_configuration, long maximum_game_start_timeout_msec, long give_up_timeout_msec)
{
	e_hopper_type hopper_type = ranked ? _hopper_type_ranked_ffa : _hopper_type_unranked_ffa;
	long game_start_timeouts[k_maximum_players];

	build_ffa_game_start_timeouts(ffa_configuration->minimum_player_count, ffa_configuration->maximum_player_count, maximum_game_start_timeout_msec, game_start_timeouts);
	build_universal(unicode_string_list_index, hopper_type, leaderboard_identifier, name, description, maximum_game_start_timeout_msec, game_start_timeouts, give_up_timeout_msec);
	m_ffa = *ffa_configuration;

	match_assert(THIS_FILE, 1029, is_valid());
}

void c_hopper_configuration::build_clan(long unicode_string_list_index, string_id name, string_id description, s_leaderboard_identifier leaderboard_identifier, s_clan_hopper_configuration const *clan_configuration, long give_up_timeout_msec)
{
	long maximum_game_start_timeout_msec = 0;
	long game_start_timeouts[k_maximum_players];

	build_team_game_start_timeouts(clan_configuration->team_count, clan_configuration->minimum_team_size, clan_configuration->maximum_team_size, maximum_game_start_timeout_msec, game_start_timeouts);
	build_universal(unicode_string_list_index, _hopper_type_clan, leaderboard_identifier, name, description, maximum_game_start_timeout_msec, game_start_timeouts, give_up_timeout_msec);
	m_clan = *clan_configuration;

	match_assert(THIS_FILE, 1055, is_valid());
}

void c_hopper_configuration::build(e_network_game_hopper hopper)
{
	match_assert(THIS_FILE, 1060, hopper>=0&&hopper<k_network_game_hopper_count);

	long unicode_string_list_index = NONE;
	s_user_interface_tag_globals const *user_interface_tag_globals = user_interface_tag_globals_try_and_get();
	if (user_interface_tag_globals)
	{
		unicode_string_list_index = user_interface_tag_globals->multiplayer_hopper_strings.index;
	}

	csmemset(this, 0, sizeof(c_hopper_configuration));

	switch (hopper)
	{
	case 0:
	{
		bool ranked = true;
		string_id name = _string_id_ffa_title;
		string_id description = _string_id_ffa_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 1;
		long maximum_game_start_timeout_msec = 30000;
		long give_up_timeout_msec = 150000;
		s_ffa_hopper_configuration ffa_configuration;
		ffa_configuration.minimum_player_count = 4;
		ffa_configuration.maximum_player_count = 8;

		build_ffa(unicode_string_list_index, ranked, name, description, leaderboard_identifier, &ffa_configuration, maximum_game_start_timeout_msec, give_up_timeout_msec);
	}
	break;
	case 1:
	{
		string_id name = _string_id_small_team_title;
		string_id description = _string_id_small_team_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 2;
		long maximum_game_start_timeout_msec = 30000;
		long give_up_timeout_msec = 150000;
		s_ranked_teams_hopper_configuration ranked_teams_configuration;
		csmemset(&ranked_teams_configuration, 0, sizeof(ranked_teams_configuration));
		ranked_teams_configuration.team_count = 2;
		ranked_teams_configuration.minimum_team_size = 3;
		ranked_teams_configuration.maximum_team_size = 4;
		ranked_teams_configuration.maximum_team_imbalance = 0;
		ranked_teams_configuration.minimum_squad_size = 1;
		ranked_teams_configuration.maximum_squad_size = 4;
		ranked_teams_configuration.enable_big_squad_restrictions = true;
		ranked_teams_configuration.minimum_big_squad_size = 3;
		ranked_teams_configuration.maximum_big_squad_size = 4;
		ranked_teams_configuration.maximum_big_squad_imbalance = 0;

		build_ranked_teams(unicode_string_list_index, name, description, leaderboard_identifier, &ranked_teams_configuration, maximum_game_start_timeout_msec, give_up_timeout_msec);
	}
	break;
	case 2:
	{
		bool ranked = true;
		string_id name = _string_id_head_to_head_title;
		string_id description = _string_id_head_to_head_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 3;
		long maximum_game_start_timeout_msec = 30000;
		long give_up_timeout_msec = 120000;
		s_ffa_hopper_configuration ffa_configuration;
		ffa_configuration.minimum_player_count = 2;
		ffa_configuration.maximum_player_count = 2;

		build_ffa(unicode_string_list_index, ranked, name, description, leaderboard_identifier, &ffa_configuration, maximum_game_start_timeout_msec, give_up_timeout_msec);
	}
	break;
	case 3:
	{
		string_id name = _string_id_big_team_title;
		string_id description = _string_id_big_team_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 4;
		long maximum_game_start_timeout_msec = 45000;
		long give_up_timeout_msec = 300000;
		s_ranked_teams_hopper_configuration ranked_teams_configuration;
		csmemset(&ranked_teams_configuration, 0, sizeof(ranked_teams_configuration));
		ranked_teams_configuration.team_count = 2;
		ranked_teams_configuration.minimum_team_size = 5;
		ranked_teams_configuration.maximum_team_size = 8;
		ranked_teams_configuration.maximum_team_imbalance = 1;
		ranked_teams_configuration.minimum_squad_size = 1;
		ranked_teams_configuration.maximum_squad_size = 5;
		ranked_teams_configuration.enable_big_squad_restrictions = true;
		ranked_teams_configuration.minimum_big_squad_size = 3;
		ranked_teams_configuration.maximum_big_squad_size = 5;
		ranked_teams_configuration.maximum_big_squad_imbalance = 2;

		build_ranked_teams(unicode_string_list_index, name, description, leaderboard_identifier, &ranked_teams_configuration, maximum_game_start_timeout_msec, give_up_timeout_msec);
	}
	break;
	case 4:
	{
		string_id name = _string_id_small_team_clanmatch_title;
		string_id description = _string_id_small_team_clanmatch_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 25;
		long give_up_timeout_msec = 120000;
		s_clan_hopper_configuration clan_configuration;
		csmemset(&clan_configuration, 0, sizeof(clan_configuration));
		clan_configuration.team_count = 2;
		clan_configuration.minimum_team_size = 3;
		clan_configuration.maximum_team_size = 4;
		clan_configuration.maximum_team_imbalance = 0;

		build_clan(unicode_string_list_index, name, description, leaderboard_identifier, &clan_configuration, give_up_timeout_msec);
	}
	break;
	case 5:
	{
		string_id name = _string_id_big_team_clanmatch_title;
		string_id description = _string_id_big_team_clanmatch_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 26;
		long give_up_timeout_msec = 120000;
		s_clan_hopper_configuration clan_configuration;
		csmemset(&clan_configuration, 0, sizeof(clan_configuration));
		clan_configuration.team_count = 2;
		clan_configuration.minimum_team_size = 6;
		clan_configuration.maximum_team_size = 8;
		clan_configuration.maximum_team_imbalance = 2;

		build_clan(unicode_string_list_index, name, description, leaderboard_identifier, &clan_configuration, give_up_timeout_msec);
	}
	break;
	case 6:
	{
		string_id name = _string_id_small_team_unranked_title;
		string_id description = _string_id_small_team_unranked_description;
		s_leaderboard_identifier leaderboard_identifier;
		leaderboard_identifier.value = 5;
		long maximum_game_start_timeout_msec = 30000;
		long give_up_timeout_msec = 150000;
		s_unranked_teams_hopper_configuration unranked_teams_configuration;
		csmemset(&unranked_teams_configuration, 0, sizeof(unranked_teams_configuration));
		unranked_teams_configuration.team_count = 2;
		unranked_teams_configuration.minimum_team_size = 2;
		unranked_teams_configuration.maximum_team_size = 4;
		unranked_teams_configuration.balance_teams = true;

		build_unranked_teams(unicode_string_list_index, name, description, leaderboard_identifier, &unranked_teams_configuration, maximum_game_start_timeout_msec, give_up_timeout_msec);
	}
	break;
	}
}

bool multiplayer_game_hopper_file_start_download(e_controller_index controller_index)
{
	bool success = false;

	if (disable_network_hopper_download)
	{
		g_multiplayer_hopper_file_interface.fake_successful_download_using_default_proc();
		success = true;
	}
	else
	{
		s_xuid xuid;
		csmemset(&xuid, 0, sizeof(s_xuid));
		success = g_multiplayer_hopper_file_interface.begin_download(controller_index, xuid,
			FLAG(_network_storage_transmission_no_auto_rety_bit) | FLAG(_network_storage_transmission_no_defaults_on_download_error_bit));
	}

	return success;
}

bool multiplayer_game_hopper_file_ready(void)
{
	return g_multiplayer_hopper_file_interface.ready();
}

void multiplayer_game_hopper_file_clear_ready_flag(void)
{
	g_multiplayer_hopper_file_interface.clear_ready_flag();
}

bool multiplayer_game_hopper_file_downloading(real *progress)
{
	bool downloading = false;

	if (g_multiplayer_hopper_file_interface.valid() && g_multiplayer_hopper_file_interface.download_in_progress())
	{
		downloading = true;

		if (progress)
		{
			g_multiplayer_hopper_file_interface.get_online_progress_ratio(progress);
		}
	}

	return downloading;
}

void multiplayer_game_hopper_file_set_simulation_type(long simulation_type)
{
	g_multiplayer_hopper_file_interface.set_simulation_type(simulation_type);
}

void multiplayer_game_hopper_file_build_default(s_multiplayer_game_config *config_file)
{
	match_assert(THIS_FILE, 1571, config_file);

	csmemset(config_file, 0, sizeof(s_multiplayer_game_config));

	for (long hopper = 0; hopper < k_network_game_hopper_count; hopper++)
	{
		c_hopper_configuration hopper_configuration;
		hopper_configuration.build((e_network_game_hopper)hopper);

		if (hopper_configuration.is_valid())
		{
			csmemcpy(&config_file->hopper_configurations[hopper], &hopper_configuration, sizeof(c_hopper_configuration));
			multiplayer_game_build_default_playlist((e_network_game_hopper)hopper, &config_file->playlists[hopper]);
		}
	}
}

static bool write_hopper_configuration_to_utility_drive(s_multiplayer_game_config *config_file)
{
	s_file_reference file_reference;
	{
		bool success = false;

		build_hopper_file_reference(&file_reference);

		if (file_create(&file_reference))
		{
			unsigned long error = 0;

			if (file_open(&file_reference, FLAG(_permission_write_bit), &error))
			{
				if (file_write(&file_reference, sizeof(s_multiplayer_game_config), config_file))
				{
					success = true;
				}

				file_close(&file_reference);
			}

			if (!success)
			{
				file_delete(&file_reference);
			}
		}

		if (success)
		{
			csmemcpy(g_hopper_configurations, config_file->hopper_configurations, sizeof(g_hopper_configurations));

			s_hopper_verification_failure failure;
			if (!multiplayer_game_hopper_store_signatures(config_file, &failure))
			{
				error(_error_silent, "failed to compute signatures for the hopper file");
				online_cheater_record_local_detection(&failure, sizeof(failure));
			}
		}

		return success;
	}
}

static void build_hopper_file_reference(s_file_reference *file_reference)
{
	match_assert(THIS_FILE, 1481, file_reference);

	file_reference_create_from_path(file_reference, "n:\\", true);
	file_reference_set_name(file_reference, k_xbox_hopper_filename);
}

static bool game_hopper_file_build_local_file(c_network_storage_item_interface *interface_item)
{
	bool success = false;

	if (interface_item->ready() && interface_item->get_last_result() == _network_storage_queue_task_result_success)
	{
		byte const *compressed_buffer = interface_item->get_readonly_payload();
		unsigned long compressed_size = interface_item->get_payload_size();

		match_assert(THIS_FILE, 1635, compressed_buffer);

		if (compressed_size > 0 && compressed_size <= k_download_buffer_max_size)
		{
			unsigned long decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

			if (decompressed_size == sizeof(s_multiplayer_game_config))
			{
				s_network_storage_file_header *temp_buffer;
				unsigned long temp_buffer_size;

				if (interface_item->get_temp_buffer(&temp_buffer, &temp_buffer_size))
				{
					unsigned long const scratch_size = k_data_decompression_scratch_size;
					match_assert(THIS_FILE, 1660, temp_buffer_size>=k_download_buffer_max_size+scratch_size+decompressed_size);

					void *scratch_buffer = offset_pointer(temp_buffer, k_download_buffer_max_size);
					s_multiplayer_game_config *decompressed_buffer =
						(s_multiplayer_game_config *)offset_pointer(temp_buffer, k_download_buffer_max_size + scratch_size);

					match_assert(THIS_FILE, 1665, offset_pointer(compressed_buffer, compressed_size)<=scratch_buffer);
					match_assert(THIS_FILE, 1666, offset_pointer(scratch_buffer, scratch_size)<=decompressed_buffer);

					unsigned long actual_size = 0;

					if (runtime_data_decompress(compressed_buffer, compressed_size, decompressed_buffer, &actual_size,
						decompressed_size, scratch_size, scratch_buffer))
					{
						match_assert(THIS_FILE, 1672, actual_size >= sizeof(s_multiplayer_game_config));

						if (write_hopper_configuration_to_utility_drive(decompressed_buffer))
						{
							success = true;
						}
						else
						{
							error(_error_silent, "NETWORK STORAGE: error decompressing hopper structure (failed to write file to disk)");
						}
					}
					else
					{
						error(_error_silent, "NETWORK STORAGE: error decompressing hopper structure (failed to decompress, %d/%d bytes)",
							actual_size, decompressed_size);
					}
				}
				else
				{
					error(_error_silent, "NETWORK STORAGE: error decompressing hopper structure (temp buffer not available)");
				}
			}
			else
			{
				error(_error_silent, "NETWORK STORAGE: error decompressing hopper structure (compressed size %d, invalid decompressed size %d != expected %d",
					compressed_size, decompressed_size, sizeof(s_multiplayer_game_config));
			}
		}
		else
		{
			error(_error_silent, "NETWORK STORAGE: error decompressing hopper structure (invalid compressed size %d outside (0, %d))",
				compressed_size, k_download_buffer_max_size);
		}
	}

	return success;
}

bool multiplayer_game_hopper_file_read_hopper_configuration(e_network_game_hopper hopper_index, c_hopper_configuration *hopper_configuration)
{
	match_assert(THIS_FILE, 1714, hopper_index>=0 && hopper_index<k_maximum_hoppers);
	match_assert(THIS_FILE, 1715, hopper_configuration);
	match_assert(THIS_FILE, 1716, g_multiplayer_hopper_file_interface.valid());

	bool success = false;

	if (g_multiplayer_hopper_file_interface.ready() && multiplayer_game_hopper_file_hopper_is_valid(hopper_index))
	{
		s_file_reference file_reference;
		build_hopper_file_reference(&file_reference);

		match_assert(THIS_FILE, 1728, file_exists(&file_reference));

		unsigned long error = 0;

		if (file_open(&file_reference, FLAG(_permission_read_bit), &error))
		{
			unsigned long file_offset = hopper_index * sizeof(c_hopper_configuration);

			if (file_set_position(&file_reference, file_offset, true) && file_read(&file_reference, sizeof(c_hopper_configuration), true, hopper_configuration))
			{
				success = true;
			}

			file_close(&file_reference);
		}
	}

	return success;
}

bool multiplayer_game_hopper_file_read_variant_playlist(e_network_game_hopper hopper_index, s_game_variant_playlist *game_variant_playlist)
{
#ifdef OPENH2_NATIVE
	/* port: reject a missing output or invalid slot before looking up the hopper. */
	if (!game_variant_playlist)
		return false;
	if (hopper_index < 0 || hopper_index >= k_maximum_hoppers)
	{
		game_variant_playlist->number_of_entries = 0;
		return false;
	}
#endif
	match_assert(THIS_FILE, 1756, hopper_index>=0 && hopper_index<k_maximum_hoppers);
	match_assert(THIS_FILE, 1757, game_variant_playlist);
	match_assert(THIS_FILE, 1758, g_multiplayer_hopper_file_interface.valid());

	bool success = false;

	if (g_multiplayer_hopper_file_interface.ready() && multiplayer_game_hopper_file_hopper_is_valid(hopper_index))
	{
		s_file_reference file_reference;
		build_hopper_file_reference(&file_reference);

		match_assert(THIS_FILE, 1769, file_exists(&file_reference));

		unsigned long error = 0;

		if (file_open(&file_reference, FLAG(_permission_read_bit), &error))
		{
			unsigned long file_offset = hopper_index * sizeof(s_game_variant_playlist) + sizeof(c_hopper_configuration) * k_maximum_hoppers;

			if (file_set_position(&file_reference, file_offset, true) && file_read(&file_reference, sizeof(s_game_variant_playlist), true, game_variant_playlist))
			{
				s_hopper_verification_failure failure;
				if (!multiplayer_game_hopper_verify_playlist(hopper_index, game_variant_playlist, &failure))
				{
					::error(_error_silent, "modified playlist found...");
					online_cheater_record_local_detection(&failure, sizeof(failure));
				}
#ifdef OPENH2_NATIVE
				/* port: publish only verified playlists that fit the TU entry table. */
				else
				{
					success = game_variant_playlist->number_of_entries >= 0 &&
						game_variant_playlist->number_of_entries <= k_maximum_playlist_entries;
				}
#else
				success = true;
#endif
			}

			file_close(&file_reference);
		}
	}
#ifdef OPENH2_NATIVE
	/* port: no entries are available after an incomplete or rejected read. */
	if (!success)
		game_variant_playlist->number_of_entries = 0;
#endif

	return success;
}

bool multiplayer_game_hopper_file_hopper_is_valid(e_network_game_hopper hopper_index)
{
	bool valid = false;

	match_assert(THIS_FILE, 1813, hopper_index>=0 && hopper_index<k_maximum_hoppers);
	match_assert(THIS_FILE, 1814, g_multiplayer_hopper_file_interface.valid());

	if (multiplayer_game_hopper_file_ready())
	{
		valid = g_hopper_configurations[hopper_index].is_valid();
	}

	return valid;
}

c_hopper_configuration const *multiplayer_game_hopper_file_get_cached_hopper_configuration(e_network_game_hopper hopper)
{
	match_assert(THIS_FILE, 1827, hopper>=0 && hopper<k_maximum_hoppers);
	match_assert(THIS_FILE, 1828, g_multiplayer_hopper_file_interface.valid());

	return &g_hopper_configurations[hopper];
}

void multiplayer_game_hopper_file_calculate_hopper_status_for_all_hoppers(void)
{
	for (long hopper_index = 0; hopper_index < k_network_game_hopper_count; hopper_index++)
	{
		e_network_game_hopper hopper = (e_network_game_hopper)hopper_index;

		if (multiplayer_game_hopper_is_valid(hopper))
		{
			g_hopper_configurations[hopper].set_status(multiplayer_game_hopper_file_calculate_hopper_status(hopper, NULL));
		}
	}
}

bool multiplayer_game_hopper_get_name(e_network_game_hopper hopper, wchar_t (&name)[k_hopper_maximum_name_length])
{
	bool success = false;

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		g_hopper_configurations[hopper].get_name(get_current_language(), name);
		success = true;
	}

	return success;
}

bool multiplayer_game_hopper_get_description(e_network_game_hopper hopper, wchar_t (&description)[k_hopper_description_length])
{
	bool success = false;

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		g_hopper_configurations[hopper].get_description(get_current_language(), description);
		success = true;
	}

	return success;
}

e_bungienet_user multiplayer_game_hopper_get_bungienet_user_restriction_level(e_network_game_hopper hopper)
{
	e_bungienet_user restriction_level = _bungienet_user_unknown;

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		restriction_level = g_hopper_configurations[hopper].get_bungienet_user_restriction_level();
	}

	return restriction_level;
}

bool multiplayer_game_hopper_get_hopper_visible_for_non_bungienet_users(e_network_game_hopper hopper)
{
	bool visible = false;

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		visible = g_hopper_configurations[hopper].get_hopper_visible_for_non_bungienet_users();
	}

	return visible;
}

e_hopper_status multiplayer_game_hopper_file_calculate_hopper_status(e_network_game_hopper hopper, e_map_id *out_missing_map_id)
{
	e_hopper_status status = _hopper_status_none;

	match_assert(THIS_FILE, 1911, hopper>=0 && hopper<k_maximum_hoppers);
	match_assert(THIS_FILE, 1912, g_multiplayer_hopper_file_interface.valid());

	if (out_missing_map_id)
	{
		*out_missing_map_id = _map_id_none;
	}

	if (g_multiplayer_hopper_file_interface.ready())
	{
		s_game_variant_playlist playlist;

		if (multiplayer_game_hopper_file_read_variant_playlist(hopper, &playlist))
		{
			status = _hopper_status_ok;

			for (long entry_index = 0; entry_index < playlist.number_of_entries; entry_index++)
			{
				e_map_id map_id = playlist.entry[entry_index].map_id;
				if (!multiplayer_game_hopper_file_map_exists(map_id))
				{
					if (g_hopper_configurations[hopper].get_status() != _hopper_status_missing_content)
					{
						NETWORK_EVENT(_network_event_level_warning, ("matchmaking:hopper: hopper %d map id %d is missing, missing content", hopper, map_id));
					}

					if (out_missing_map_id)
					{
						*out_missing_map_id = map_id;
					}

					status = _hopper_status_missing_content;
				}
			}
		}
		else
		{
			status = _hopper_status_missing_content;

			if (g_hopper_configurations[hopper].get_status() != _hopper_status_missing_content)
			{
				NETWORK_EVENT(_network_event_level_error, ("matchmaking:hopper: hopper %d configuration is missing, missing content", hopper));
			}
		}
	}

	g_hopper_configurations[hopper].set_status(status);

	return status;
}

bool multiplayer_game_hopper_file_map_exists(e_map_id map_id)
{
	bool exists = false;
	s_multiplayer_ui_level_definition const *multiplayer_ui_level = levels_get_multiplayer_ui_level(map_id);

	if (multiplayer_ui_level)
	{
		exists = true;
	}

	return exists;
}
