/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game_engine_util.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "memory/secure_signature.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "tag_files/files.h"
#include "text/unicode.h"
#ifdef OPENH2_NATIVE
/* port: share the record size and title lifetime with the native drive. */
#include "xbox/preferences.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\main\\game_preferences.cpp"

enum
{
	k_global_preferences_version = 8,
	k_global_preferences_name_length = 32
};

/* ---------- types */

struct s_global_preferences_data
{
	long version;
	e_language last_language;
	e_language last_font_language;
	e_map_id last_campaign_level;
	s_file_last_modification_date last_fonts_modification_date;
	wchar_t last_used_player_profile_names[k_number_of_controllers][k_global_preferences_name_length];
	wchar_t last_used_custom_game_variant_name[k_global_preferences_name_length];
	e_map_id last_used_custom_game_map;
	e_network_game_hopper last_used_xbox_live_hopper;
	long last_campaign_difficulty;
	long last_campaign_difficulty_coop;
	s_network_bandwidth_persistent_data bandwidth_persistent_data;
	long build_number;
	real betrayal_count;
	long eviction_count;
	e_main_menu_item last_main_menu_item;
	e_xbox_live_main_menu_item last_xbox_live_main_menu_item;
};

struct s_global_preferences
{
	s_secure_signature signature;
	s_global_preferences_data data;
};

struct s_global_preferences_globals
{
	bool initialized;
	bool dirty;
	s_file_handle file;
	s_global_preferences current;
	s_global_preferences writing;
	long task;
	bool ready_to_write;
};

/* ---------- prototypes */

static void global_preferences_write(void);
static void global_preferences_init(void);
static void global_preferences_create_default(void);
static void global_preferences_make_safe(s_global_preferences *preferences);

/* ---------- globals */

#ifdef TAG_BUILD
char const *k_global_preferences_path = "bin\\saved_game_files\\preferences.dat";
#else
char const *k_global_preferences_path = "z:\\preferences.dat";
#endif

static s_global_preferences_globals g_global_preferences;

#ifdef OPENH2_NATIVE
/* port: a new title can start in the same process after the worker stops. */
static_assert(sizeof(s_global_preferences_data) == 0x1E8);
static_assert(sizeof(s_global_preferences) == k_global_preferences_file_size);

void global_preferences_reset(void)
{
	csmemset(&g_global_preferences, 0, sizeof(g_global_preferences));
}
#endif

/* ---------- code */

void global_preferences_initialize(void)
{
	global_preferences_init();
}

void global_preferences_dispose(void)
{
	global_preferences_update();
}

void global_preferences_update(void)
{
	if (g_global_preferences.dirty)
	{
		global_preferences_write();
	}
}

void global_preferences_flush(void)
{
	if (file_handle_is_valid(g_global_preferences.file))
	{
		async_yield_until_done(&g_global_preferences.ready_to_write, false);
		global_preferences_update();
		async_yield_until_done(&g_global_preferences.ready_to_write, false);
		match_assert(THIS_FILE, 148, !g_global_preferences.dirty);
		async_flush_file_blocking(g_global_preferences.file, _async_category_saved_games);
	}
}

void global_preferences_set_last_campaign_level(e_map_id map_id)
{
	g_global_preferences.current.data.last_campaign_level = map_id;
	g_global_preferences.dirty = true;
}

e_map_id global_preferences_get_last_campaign_level(void)
{
	return g_global_preferences.current.data.last_campaign_level;
}

void global_preferences_set_last_language(e_language language)
{
	match_assert(THIS_FILE, 175, 0<=language && language<k_language_count);

	g_global_preferences.current.data.last_language = language;
	g_global_preferences.dirty = true;
}

e_language global_preferences_get_last_language(void)
{
	return g_global_preferences.current.data.last_language;
}

void global_preferences_set_last_font_language(e_language language)
{
	match_assert(THIS_FILE, 192, (language == _language_invalid) || (0<=language && language<k_language_count));

	g_global_preferences.current.data.last_font_language = language;
	g_global_preferences.dirty = true;
}

e_language global_preferences_get_last_font_language(void)
{
	return g_global_preferences.current.data.last_font_language;
}

void global_preferences_set_last_fonts_modification_date(s_file_last_modification_date const *date)
{
	match_assert(THIS_FILE, 209, date!=NULL);

	csmemcpy(&g_global_preferences.current.data.last_fonts_modification_date, date, sizeof(g_global_preferences.current.data.last_fonts_modification_date));
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_fonts_modification_date(s_file_last_modification_date *date)
{
	match_assert(THIS_FILE, 223, date!=NULL);

	csmemcpy(date, &g_global_preferences.current.data.last_fonts_modification_date, sizeof(g_global_preferences.current.data.last_fonts_modification_date));
}

void global_preferences_set_last_used_player_profile(e_controller_index controller, wchar_t const *const profile_name)
{
	match_assert(THIS_FILE, 236, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 237, profile_name!=NULL);

	ustrnzcpy(g_global_preferences.current.data.last_used_player_profile_names[controller], profile_name, k_global_preferences_name_length);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_used_player_profile(e_controller_index controller, long *player_profile_index)
{
	match_assert(THIS_FILE, 252, 0<=controller && controller<k_number_of_controllers);

#ifdef OPENH2_NATIVE
	/* port: global_preferences_make_safe leaves the loaded names unchecked.
	   Don't let a malformed name extend into the next controller's slot. */
	wchar_t const *profile_name = g_global_preferences.current.data.last_used_player_profile_names[controller];
	if (ustrnlen(profile_name, k_global_preferences_name_length) == k_global_preferences_name_length)
	{
		if (player_profile_index)
			*player_profile_index = NONE;
		error(_error_silent, "unterminated player profile name in preferences");
		return;
	}
#endif
	if (!player_profile_get_by_name(g_global_preferences.current.data.last_used_player_profile_names[controller], NULL, player_profile_index))
	{
		error(_error_silent, "failed to retrieve preferred player profile!!!");
	}
}

void global_preferences_set_last_used_custom_game_variant(wchar_t const *const variant_name)
{
	match_assert(THIS_FILE, 267, variant_name!=NULL);

	ustrnzcpy(g_global_preferences.current.data.last_used_custom_game_variant_name, variant_name, k_global_preferences_name_length);
	g_global_preferences.dirty = true;
}

long global_preferences_get_last_used_custom_game_variant(s_game_variant *variant)
{
	long profile_index = NONE;
	bool found = game_variant_get_by_name(g_global_preferences.current.data.last_used_custom_game_variant_name, variant, &profile_index);

	if (!found)
	{
		build_default_game_variant(variant, _game_variant_type_slayer);
		profile_index = NONE;
	}

	match_assert(THIS_FILE, 291, game_engine_variant_is_valid(variant));

	return profile_index;
}

void global_preferences_set_last_used_custom_game_map(e_map_id map_id)
{
	g_global_preferences.current.data.last_used_custom_game_map = map_id;
	g_global_preferences.dirty = true;
}

e_map_id global_preferences_get_last_used_custom_game_map(void)
{
	e_map_id map_id = g_global_preferences.current.data.last_used_custom_game_map;

	return map_id;
}

void global_preferences_set_last_used_xbox_live_hopper(e_network_game_hopper hopper)
{
	if (hopper != _network_game_hopper_none)
	{
		match_assert(THIS_FILE, 318, hopper>=0&&hopper<k_network_game_hopper_count);

		g_global_preferences.current.data.last_used_xbox_live_hopper = hopper;
		g_global_preferences.dirty = true;
	}
}

void global_preferences_get_last_used_xbox_live_hopper(e_network_game_hopper *hopper)
{
	match_assert(THIS_FILE, 330, hopper!=NULL);

	*hopper = g_global_preferences.current.data.last_used_xbox_live_hopper;
}

void global_preferences_set_last_campaign_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 340, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.current.data.last_campaign_difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty(long *difficulty)
{
	match_assert(THIS_FILE, 352, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.current.data.last_campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_last_campaign_difficulty_coop(long difficulty)
{
	match_assert(THIS_FILE, 362, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.current.data.last_campaign_difficulty_coop = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty_coop(long *difficulty)
{
	match_assert(THIS_FILE, 374, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.current.data.last_campaign_difficulty_coop, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_bandwidth_persistent_data(s_network_bandwidth_persistent_data const *persistent_data)
{
	match_assert(THIS_FILE, 384, persistent_data);

	g_global_preferences.current.data.bandwidth_persistent_data = *persistent_data;
	g_global_preferences.dirty = true;
}

void global_preferences_get_bandwidth_persistent_data(s_network_bandwidth_persistent_data *persistent_data)
{
	match_assert(THIS_FILE, 394, persistent_data);

	*persistent_data = g_global_preferences.current.data.bandwidth_persistent_data;
}

static void global_preferences_write(void)
{
	if (g_global_preferences.dirty && g_global_preferences.ready_to_write)
	{
		if (0 != csmemcmp(&g_global_preferences.current.data, &g_global_preferences.writing.data, sizeof(s_global_preferences_data)))
		{
			match_assert(THIS_FILE, 409, g_global_preferences.ready_to_write);

			csmemcpy(&g_global_preferences.writing.data, &g_global_preferences.current.data, sizeof(s_global_preferences_data));

			s_secure_signature secure_signature;
			bool secure_signature_valid = false;

			if (secure_signature_process_begin() && secure_signature_process_update(sizeof(s_global_preferences_data), (unsigned char *)&g_global_preferences.writing.data))
			{
				secure_signature_valid = secure_signature_process_end(&secure_signature);
			}

			if (file_handle_is_valid(g_global_preferences.file) && secure_signature_valid)
			{
				c_write_position_flags write_position_flags;

				write_position_flags.clear();
				write_position_flags.set(_write_position_flush_bit, true);

				g_global_preferences.writing.signature = secure_signature;
				g_global_preferences.task = async_write_position_ex(
					g_global_preferences.file,
					&g_global_preferences.writing,
					sizeof(s_global_preferences),
					0,
					write_position_flags,
					_async_category_saved_games,
					_async_priority_important_non_blocking,
					NULL,
					&g_global_preferences.ready_to_write);
			}
		}

		g_global_preferences.dirty = false;
	}
}

static void global_preferences_init(void)
{
	bool success = false;
	s_global_preferences stored_preferences;
	long volatile bytes_read;

	if (!g_global_preferences.initialized)
	{
		g_global_preferences.initialized = true;

		async_create_file(
			k_global_preferences_path,
			FLAG(_permission_read_bit) | FLAG(_permission_write_bit),
			_open_disposition_open_always,
			FLAG(_file_flag_sequential_scan_bit),
			_async_category_saved_games,
			_async_priority_blocking_generic,
			&g_global_preferences.file,
			&g_global_preferences.ready_to_write);
		async_yield_until_done(&g_global_preferences.ready_to_write, false);

		if (file_handle_is_valid(g_global_preferences.file))
		{
			async_read_position(
				g_global_preferences.file,
				&stored_preferences,
				sizeof(s_global_preferences),
				0,
				_async_category_saved_games,
				_async_priority_blocking_generic,
				&bytes_read,
				&g_global_preferences.ready_to_write);
			async_yield_until_done(&g_global_preferences.ready_to_write, false);

			s_secure_signature secure_signature;
			bool secure_signature_valid = false;

			if (secure_signature_process_begin() && secure_signature_process_update(sizeof(s_global_preferences_data), (unsigned char *)&stored_preferences.data))
			{
				secure_signature_valid = secure_signature_process_end(&secure_signature);
			}

			success = true;
			success &= stored_preferences.data.version == k_global_preferences_version;
			success &= secure_signature_valid && csmemcmp(&secure_signature, &stored_preferences.signature, sizeof(s_secure_signature)) == 0;
			success &= bytes_read == sizeof(s_global_preferences);

			if (success)
			{
				global_preferences_make_safe(&stored_preferences);

				g_global_preferences.ready_to_write = true;
				csmemcpy(&g_global_preferences.current, &stored_preferences, sizeof(s_global_preferences));
				csmemcpy(&g_global_preferences.writing.data, &g_global_preferences.current.data, sizeof(s_global_preferences_data));
			}
		}

		if (!success)
		{
			global_preferences_create_default();

			if (file_handle_is_valid(g_global_preferences.file))
			{
				global_preferences_flush();
				g_global_preferences.task = async_set_file_size(
					g_global_preferences.file,
					sizeof(s_global_preferences),
					_async_category_saved_games,
					_async_priority_important_non_blocking,
					NULL,
					&g_global_preferences.ready_to_write);
			}
		}
	}
}

static void global_preferences_create_default(void)
{
	csmemset(&g_global_preferences.current, 0, sizeof(g_global_preferences.current));

	g_global_preferences.current.data.version = k_global_preferences_version;
	g_global_preferences.current.data.last_language = _language_invalid;
	g_global_preferences.current.data.last_font_language = _language_invalid;
	g_global_preferences.current.data.build_number = 0;
	g_global_preferences.current.data.last_campaign_difficulty = _campaign_difficulty_level_normal;
	g_global_preferences.current.data.last_campaign_difficulty_coop = _campaign_difficulty_level_normal;

	csmemset(&g_global_preferences.writing.data, 0, sizeof(g_global_preferences.writing.data));
	g_global_preferences.dirty = true;
}

static void global_preferences_make_safe(s_global_preferences *preferences)
{
	preferences->data.last_used_custom_game_variant_name[k_global_preferences_name_length - 1] = L'\0';

	for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		/* an original bug: this should be preferences, which is copied over g_global_preferences.current afterwards; the names just read stay unchecked */
		wchar_t *profile_name = g_global_preferences.current.data.last_used_player_profile_names[controller_index];

		profile_name[k_global_preferences_name_length - 1] = L'\0';
	}

	if (preferences->data.last_language < k_first_language || preferences->data.last_language >= k_language_count)
	{
		preferences->data.last_language = _language_invalid;
	}

	if (preferences->data.last_font_language < k_first_language || preferences->data.last_font_language >= k_language_count)
	{
		preferences->data.last_font_language = _language_invalid;
	}

	preferences->data.last_used_xbox_live_hopper = (e_network_game_hopper)PIN(preferences->data.last_used_xbox_live_hopper, 0, k_network_game_hopper_count - 1);
	preferences->data.last_campaign_difficulty = PIN(preferences->data.last_campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);
	preferences->data.last_campaign_difficulty_coop = PIN(preferences->data.last_campaign_difficulty_coop, 0, k_campaign_difficulty_levels_count - 1);

	if (preferences->data.bandwidth_persistent_data.qos_sample_count >= 0
		&& preferences->data.bandwidth_persistent_data.qos_sample_count <= NUMBEROF(preferences->data.bandwidth_persistent_data.qos_sample_bps)
		&& preferences->data.bandwidth_persistent_data.bandwidth_measurement_count >= 0
		&& preferences->data.bandwidth_persistent_data.bandwidth_measurement_count <= NUMBEROF(preferences->data.bandwidth_persistent_data.bandwidth_measurement_successful_bps))
	{
		/* the measurements can be used */
	}
	else
	{
		csmemset(&preferences->data.bandwidth_persistent_data, 0, sizeof(preferences->data.bandwidth_persistent_data));
	}
}

long global_preferences_get_build_number(void)
{
	return g_global_preferences.current.data.build_number;
}

void global_preferences_set_build_number(long build_number)
{
	g_global_preferences.current.data.build_number = build_number;
	g_global_preferences.dirty = true;
}

real global_preferences_get_betrayal_count(void)
{
	return g_global_preferences.current.data.betrayal_count;
}

void global_preferences_set_betrayal_count(real betrayal_count)
{
	g_global_preferences.current.data.betrayal_count = betrayal_count;
	g_global_preferences.dirty = true;
}

long global_preferences_get_eviction_count(void)
{
	return g_global_preferences.current.data.eviction_count;
}

void global_preferences_set_eviction_count(long eviction_count)
{
	g_global_preferences.current.data.eviction_count = eviction_count;
	g_global_preferences.dirty = true;
}

void global_preferences_invalidate_maps(void)
{
	g_global_preferences.current.data.build_number = 0;
	g_global_preferences.dirty = true;
}

e_main_menu_item global_preferences_get_last_main_menu_item(void)
{
	return g_global_preferences.current.data.last_main_menu_item;
}

void global_preferences_set_last_main_menu_item(e_main_menu_item item)
{
	g_global_preferences.current.data.last_main_menu_item = item;
	g_global_preferences.dirty = true;
}

e_xbox_live_main_menu_item global_preferences_get_last_xbox_live_main_menu_item(void)
{
	return g_global_preferences.current.data.last_xbox_live_main_menu_item;
}

void global_preferences_set_last_xbox_live_main_menu_item(e_xbox_live_main_menu_item item)
{
	g_global_preferences.current.data.last_xbox_live_main_menu_item = item;
	g_global_preferences.dirty = true;
}
