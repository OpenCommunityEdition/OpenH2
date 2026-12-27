#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game_engine_util.h"
#include "filesys/pc_file_system.h"
#include "input/controllers.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "main/map_manager.h"
#include "memory/secure_signature.h"
#include "memory/static_arrays.h"
#ifndef TAG_BUILD
#include "networking/logic/network_bandwidth.h"
#endif
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "text/unicode.h"
#include "architect/h2alang/h2alang.h"

#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\game_preferences.cpp"

enum
{
	k_global_preferences_name_length = 32
};

/* ---------- types */

// Only offsets established by reads or writes in the matched accessors.
struct s_global_preferences_globals
{
	byte unknown0;
	bool dirty;
	byte unknown2[0x2a];
	e_language last_language;
	e_language last_font_language;
	byte unknown34[0x10];
	s_file_last_modification_date last_fonts_modification_date;
	wchar_t last_used_player_profile_names[k_number_of_controllers][k_global_preferences_name_length];
	byte unknown14C[0x75c];
	s_map_id last_used_custom_game_map_id;
	byte unknown908[0x14];
	long last_campaign_difficulty;
	long last_campaign_difficulty_coop;
	s_network_bandwidth_persistent_data bandwidth_persistent_data;
	byte unknown990[4];
	real betrayal_count;
	long eviction_count;
};

void global_preferences_init(void);
static s_global_preferences_globals g_global_preferences;

void global_preferences_initialize(void)
{
	global_preferences_init();
}

void global_preferences_set_last_language(e_language language)
{
	match_assert(THIS_FILE, 202, 0<=language && language<k_language_count);

	g_global_preferences.last_language = language;
	g_global_preferences.dirty = true;
}

void global_preferences_set_last_font_language(e_language language)
{
	match_assert(THIS_FILE, 219, (language == _language_invalid) || (0<=language && language<k_language_count));

	g_global_preferences.last_font_language = language;
	g_global_preferences.dirty = true;
}

e_language global_preferences_get_last_font_language(void)
{
	return g_global_preferences.last_font_language;
}

void global_preferences_set_last_fonts_modification_date(s_file_last_modification_date const *date)
{
	match_assert(THIS_FILE, 236, date!=NULL);

	memcpy(&g_global_preferences.last_fonts_modification_date, date, sizeof(g_global_preferences.last_fonts_modification_date));
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_fonts_modification_date(s_file_last_modification_date *date)
{
	match_assert(THIS_FILE, 250, date!=NULL);

	memcpy(date, &g_global_preferences.last_fonts_modification_date, sizeof(g_global_preferences.last_fonts_modification_date));
}

void global_preferences_set_last_used_player_profile(e_controller_index controller, wchar_t const *const profile_name)
{
	match_assert(THIS_FILE, 263, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 264, profile_name!=NULL);

	ustrnzcpy(g_global_preferences.last_used_player_profile_names[controller], profile_name, k_global_preferences_name_length);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_used_player_profile(e_controller_index controller, long *player_profile_index)
{
	match_assert(THIS_FILE, 279, 0<=controller && controller<k_number_of_controllers);

	if (!player_profile_get_by_name(g_global_preferences.last_used_player_profile_names[controller], NULL, player_profile_index))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2270).c_str());
#else
		error(_error_silent, "failed to retrieve preferred player profile!!!");
#endif
	}
}

void global_preferences_set_last_used_custom_game_map_id(s_map_id const *map_id)
{
	match_assert(THIS_FILE, 340, map_id!=NULL);

	g_global_preferences.last_used_custom_game_map_id = *map_id;
	g_global_preferences.dirty = true;
}

void global_preferences_set_last_campaign_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 377, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.last_campaign_difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty(long *difficulty)
{
	match_assert(THIS_FILE, 389, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.last_campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_last_campaign_difficulty_coop(long difficulty)
{
	match_assert(THIS_FILE, 399, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.last_campaign_difficulty_coop = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty_coop(long *difficulty)
{
	match_assert(THIS_FILE, 411, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.last_campaign_difficulty_coop, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_bandwidth_persistent_data(s_network_bandwidth_persistent_data const *persistent_data)
{
	match_assert(THIS_FILE, 421, persistent_data);

#ifndef TAG_BUILD
	g_global_preferences.bandwidth_persistent_data = *persistent_data;
#endif
	g_global_preferences.dirty = true;
}

void global_preferences_get_bandwidth_persistent_data(s_network_bandwidth_persistent_data *persistent_data)
{
	match_assert(THIS_FILE, 431, persistent_data);

#ifndef TAG_BUILD
	*persistent_data = g_global_preferences.bandwidth_persistent_data;
#endif
}

real global_preferences_get_betrayal_count(void)
{
	return g_global_preferences.betrayal_count;
}

void global_preferences_set_betrayal_count(real betrayal_count)
{
	g_global_preferences.betrayal_count = betrayal_count;
	g_global_preferences.dirty = true;
}

long global_preferences_get_eviction_count(void)
{
	return g_global_preferences.eviction_count;
}

void global_preferences_set_eviction_count(long eviction_count)
{
	g_global_preferences.eviction_count = eviction_count;
	g_global_preferences.dirty = true;
}
