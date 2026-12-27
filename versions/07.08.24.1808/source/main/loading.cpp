/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/loading.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"

#ifndef TAG_BUILD
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\main\\loading.cpp"

enum
{
	k_milliseconds_per_second = 1000,
	k_loading_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_text_length = 24576
};

/* ---------- types */

#ifndef TAG_BUILD
struct s_main_loading_action
{
	char const *map_name;
	e_cache_file_load_action action;
	bool start_only;
};

#endif
struct s_loading_globals
{
	wchar_t const *blocking_map_name;
	bool tag_load_in_progress;
	unsigned long tag_load_start_milliseconds;
#ifdef TAG_BUILD
	long tag_load_structure_bsp_index;
	wchar_t tag_load_name[256];
	unsigned long tag_load_progress_start_milliseconds;
	unsigned long tag_load_progress_last_render_milliseconds;
#endif
	bool progress_valid;
#ifdef TAG_BUILD
	wchar_t progress_string[256];
#else
	char progress_string[256];
#endif
	unsigned long progress_last_render_milliseconds;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool cache_files_copy_in_progress(void);
#else
static bool main_loading_get_action(s_main_loading_action *out_action);

/* in interface/user_interface_networking.cpp */
bool user_interface_game_settings_get_map(e_campaign_id *campaign_id, e_map_id *map_id, s_map_id const **custom_map_id);
#endif
static char const *get_next_scenario_path(void);
#ifdef TAG_BUILD
static void main_loading_progress_new(wchar_t const *description, void *user_data);
static void main_loading_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data);
static void main_loading_progress_done(wchar_t const *description, void *user_data);
#else
static void main_loading_progress_new(char const *description, void *user_data);
static void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data);
static void main_loading_progress_done(char const *description, void *user_data);
#endif
static void main_loading_progress_render(void);
#ifdef TAG_BUILD
static void main_tag_load_progress(unsigned long group_tag, char const *tag_name);
#endif

/* ---------- globals */

long main_loaded_tag_count; /* sapien's loading window reads it */
static s_loading_globals loading_globals;

bool disable_progress_screen;

#ifdef TAG_BUILD
static tag_load_progress_callback previous_tag_load_progress_callback;
#endif

/* ---------- code */

void main_loading_initialize(void)
{
	progress_callbacks callbacks;

	csmemset(&callbacks, 0, sizeof(callbacks));
	callbacks.new_proc = main_loading_progress_new;
	callbacks.update_proc = main_loading_progress_update;
	callbacks.done_proc = main_loading_progress_done;
	progress_set_default_callbacks(&callbacks);

	loading_globals.progress_valid = false;
}

void main_loading_idle(void)
{
#ifndef TAG_BUILD
	s_main_loading_action action;

	if (main_loading_get_action(&action))
	{
		if (action.start_only)
		{
			cache_files_copy_next_map(action.map_name, action.action);
		}
		else
		{
			cache_files_copy_map(action.map_name, action.action);
		}
	}
	else
	{
		cache_files_copy_next_map(NULL, _cache_file_load_action_precache_level);
	}
#endif
}

#ifndef TAG_BUILD
static bool main_loading_get_action(s_main_loading_action *out_action)
{
	static long introduction_moved_file_count = NONE;
	static long main_menu_moved_file_count = NONE;
	static long multiplayer_shared_moved_file_count = NONE;
	static long single_player_shared_moved_file_count = NONE;
	static e_cache_file_status introduction_status = _cache_file_not_loaded;
	static e_cache_file_status main_menu_status = _cache_file_not_loaded;
	static e_cache_file_status multiplayer_shared_status = _cache_file_not_loaded;
	static e_cache_file_status single_player_shared_status = _cache_file_not_loaded;
	scenario const *scenario = global_scenario_try_and_get();
	bool desire_introduction = user_interface_get_last_campaign_level() == _map_id_first;
	bool level_loaded = scenario != NULL;
	bool main_menu_loaded = false;
	bool solo_level_loaded = false;
	s_main_loading_action action;

	/* the status of a file is only asked for again when a file has been moved */
	if (introduction_status != _cache_file_loaded && cache_files_get_moved_file_count() != introduction_moved_file_count)
	{
		introduction_moved_file_count = cache_files_get_moved_file_count();
		introduction_status = cache_files_get_file_status(k_introduction_scenario_tag);
	}

	if (main_menu_status != _cache_file_loaded && cache_files_get_moved_file_count() != main_menu_moved_file_count)
	{
		main_menu_moved_file_count = cache_files_get_moved_file_count();
		main_menu_status = cache_files_get_file_status(k_main_menu_scenario_tag);
	}

	if (multiplayer_shared_status != _cache_file_loaded && cache_files_get_moved_file_count() != multiplayer_shared_moved_file_count)
	{
		multiplayer_shared_moved_file_count = cache_files_get_moved_file_count();
		multiplayer_shared_status = cache_files_get_file_status(k_multiplayer_shared_scenario_tag);
	}

	if (single_player_shared_status != _cache_file_loaded && cache_files_get_moved_file_count() != single_player_shared_moved_file_count)
	{
		single_player_shared_moved_file_count = cache_files_get_moved_file_count();
		single_player_shared_status = cache_files_get_file_status(k_single_player_shared_scenario_tag);
	}

	{
		e_campaign_id lifecycle_campaign;
		e_map_id lifecycle_map;
		s_map_id const *lifecycle_custom_map_id;

		if (user_interface_game_settings_get_map(&lifecycle_campaign, &lifecycle_map, &lifecycle_custom_map_id))
		{
			desire_introduction = false;
		}
	}

	if (level_loaded)
	{
		main_menu_loaded = scenario->type == _scenario_type_main_menu;
		solo_level_loaded = scenario->type == _scenario_type_solo;
	}

	action.start_only = true;
	action.map_name = NULL;
	action.action = _cache_file_load_action_precache_level;

	if (main_menu_status == _cache_file_not_loaded)
	{
		action.map_name = k_main_menu_scenario_tag;
		action.action = _cache_file_load_action_precache_main_menu;
	}
	else if (multiplayer_shared_status == _cache_file_not_loaded)
	{
		action.map_name = k_multiplayer_shared_scenario_tag;
		action.action = _cache_file_load_action_precache_multiplayer_shared_level;
	}
	else if ((main_menu_loaded || !level_loaded) && desire_introduction && (introduction_status == _cache_file_not_loaded || introduction_status == _cache_file_pending))
	{
		action.map_name = k_introduction_scenario_tag;
		action.action = _cache_file_load_action_introduction;
	}
	else if (main_menu_loaded && !desire_introduction && introduction_status == _cache_file_failed_to_load) // 2004 compares the load action here; both constants are 4
	{
		action.start_only = false;
		action.map_name = k_introduction_scenario_tag;
		action.action = _cache_file_load_action_precache_level;
	}
	else if (single_player_shared_status == _cache_file_not_loaded)
	{
		action.map_name = k_single_player_shared_scenario_tag;
		action.action = _cache_file_load_action_precache_single_player_shared_level;
	}
	else if (solo_level_loaded)
	{
		char const *next_scenario_path = get_next_scenario_path();

		if (next_scenario_path)
		{
			action.map_name = next_scenario_path;
			action.action = _cache_file_load_action_precache_level;
		}
	}
	else if (main_menu_loaded && !bink_playback_active())
	{
		char const *last_scenario_path = user_interface_get_last_campaign_level_path();

		if (last_scenario_path)
		{
			action.map_name = last_scenario_path;
			action.action = _cache_file_load_action_precache_level;
		}
	}

	if (out_action)
	{
		*out_action = action;
	}

	return action.map_name != NULL;
}

#endif

bool main_loading_is_idle(void)
{
	bool idle = true;

	if (cache_files_copy_in_progress())
	{
		idle = false;
	}

	return idle;
}

#ifdef TAG_BUILD
/* the tools do not copy maps */
static bool cache_files_copy_in_progress(void)
{
	return false;
}
#endif

void main_loading_dispose(void)
{
	loading_globals.progress_valid = false;
	progress_set_default_callbacks(NULL);
}

bool main_load_map(wchar_t const *map_name, e_map_load_type map_load_type)
{
	bool success = true;

#ifndef TAG_BUILD
	char utf8_map_name[MAX_PATH];
	e_cache_file_status map_file_status;

	if (!WideCharToMultiByte(CP_UTF8, 0, map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 370, false);
	}

	map_file_status = cache_files_get_file_status(utf8_map_name);

	if (map_file_status != _cache_file_loaded && map_file_status != _cache_file_failed_to_load)
	{
		e_cache_file_load_action action = _cache_file_load_action_precache_level;
		bool blocking_load = false;

		switch (map_load_type)
		{
		case _map_load_type_precache:
			action = _cache_file_load_action_precache_level;
			break;
		case _map_load_type_pending:
			action = _cache_file_load_action_request_level;
			break;
		case _map_load_type_immediate:
			action = _cache_file_load_action_console_command;
			blocking_load = true;
			break;
		default:
			match_unreachable(THIS_FILE, 396);
			break;
		}

		if (cache_files_get_load_action(utf8_map_name) < action)
		{
			cache_files_copy_map(utf8_map_name, action);
		}

		if (blocking_load)
		{
			e_cache_file_status status;

			loading_globals.blocking_map_name = map_name;
			main_kick_startup_masking_sequence(true);

			do
			{
				real progress = cache_files_individual_map_progress(utf8_map_name);

				main_loading_idle();
				cache_files_copy_next_map(utf8_map_name, action);
				cache_files_copy_do_work();
				SwitchToThread();

				if (bink_playback_active())
				{
					main_loop_pregame(_main_pregame_frame_normal, NULL);
				}
				else
				{
					main_loop_blocking_load(progress);
				}

				status = cache_files_get_file_status(utf8_map_name);
			} while (status == _cache_file_loading || status == _cache_file_pending || status == _cache_file_not_loaded);

			bink_notify_load_masking_complete();

			while (bink_playback_active())
			{
				input_update();
				bink_playback_update();
				main_loop_pregame(_main_pregame_frame_normal, NULL);
			}

			loading_globals.blocking_map_name = NULL;
			map_file_status = cache_files_get_file_status(utf8_map_name);
		}
	}

	if (map_load_type == _map_load_type_immediate)
	{
		if (map_file_status == _cache_file_failed_to_load)
		{
			error(_error_log, "");
			error(_error_log, "CACHE FILE FAILED TO LOAD: %s", map_name);
			success = false;
		}
		else
		{
			match_assert(THIS_FILE, 472, map_file_status==_cache_file_loaded);
		}
	}

#endif
	return success;
}

e_map_load_status main_load_map_status_secure(s_map_id const *map_id)
{
	e_map_load_status status = _map_load_status_none;

#ifdef TAG_BUILD
	status = _map_load_status_loaded;
#else
	switch (cache_files_get_secure_file_status(map_id))
	{
	case _cache_file_loaded:
		status = _map_load_status_loaded;
		break;
	case _cache_file_failed_to_load:
		status = _map_load_status_failed_to_load;
		break;
	default:
		match_unreachable(THIS_FILE, 497);
		break;
	}
#endif

	return status;
}

e_map_load_status main_load_map_status(wchar_t const *map_name)
{
	e_map_load_status status = _map_load_status_none;

#ifdef TAG_BUILD
	status = _map_load_status_loaded;
#else
	char utf8_map_name[MAX_PATH];

	if (!WideCharToMultiByte(CP_UTF8, 0, map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 518, false);
	}

	switch (cache_files_get_file_status(utf8_map_name))
	{
	case _cache_file_not_loaded:
		status = _map_load_status_none;
		break;
	case _cache_file_pending:
	case _cache_file_loading:
		status = _map_load_status_loading;
		break;
	case _cache_file_loaded:
		status = _map_load_status_loaded;
		break;
	case _cache_file_failed_to_load:
		status = _map_load_status_failed_to_load;
		break;
	default:
		match_unreachable(THIS_FILE, 540);
		break;
	}
#endif

	return status;
}

bool main_load_next_map_loading(void)
{
	bool next_map_loading = false;
	char const *next_map_path = get_next_scenario_path();

	if (next_map_path)
	{
		wchar_t next_map_path_wide[256];

		if (!MultiByteToWideChar(CP_UTF8, 0, next_map_path, -1, next_map_path_wide, NUMBEROF(next_map_path_wide)))
		{
			match_assert(THIS_FILE, 561, false);

			return next_map_loading;
		}

		switch (main_load_map_status(next_map_path_wide))
		{
		case _map_load_status_loaded:
		case _map_load_status_failed_to_load:
			next_map_loading = false;
			break;
		default:
			next_map_loading = true;
			break;
		}
	}

	return next_map_loading;
}

static char const *get_next_scenario_path(void)
{
	char const *next_map_path = NULL;
	game_options const *options = game_options_get();

	if (options && options->game_mode == _game_mode_campaign)
	{
		e_campaign_id campaign_id = options->campaign_id;
		e_map_id map_id = options->map_id;

		if (campaign_id == _campaign_id_none)
		{
			campaign_id = levels_get_campaign_id_from_path(options->scenario_path);
			map_id = levels_get_map_id_from_path(options->scenario_path);
		}

		if (campaign_id != _campaign_id_none)
		{
			e_map_id next_campaign_map_id = levels_get_campaign_next_map_id(campaign_id, map_id);

			if (next_campaign_map_id != _map_id_none)
			{
				s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(campaign_id, next_campaign_map_id);

				if (level_data)
				{
					next_map_path = level_data->scenario_file;
				}
			}
		}
	}

	return next_map_path;
}

bool main_blocking_load_in_progress(real *progress)
{
	bool blocking_load_in_progress = false;

	if (progress)
	{
		*progress = 1.0f;
	}

#ifndef TAG_BUILD
	if (loading_globals.blocking_map_name)
	{
		char utf8_map_name[MAX_PATH];
		e_cache_file_status status;
		bool done;

		if (!WideCharToMultiByte(CP_UTF8, 0, loading_globals.blocking_map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
		{
			match_assert(THIS_FILE, 596, false);
		}

		status = cache_files_get_file_status(utf8_map_name);
		done = status == _cache_file_loaded || status == _cache_file_failed_to_load;

		if (!done)
		{
			if (progress)
			{
				*progress = cache_files_individual_map_progress(utf8_map_name);
			}

			blocking_load_in_progress = true;
		}
	}

#endif
	return blocking_load_in_progress;
}

void main_tag_load_begin(long game_mode, long structure_bsp_index, wchar_t const *map_or_bsp_name)
{
	match_assert(THIS_FILE, 621, map_or_bsp_name);
	match_assert(THIS_FILE, 622, !loading_globals.tag_load_in_progress);

	tag_load_missing_tags_reset();
	loading_globals.tag_load_in_progress = true;
	loading_globals.tag_load_start_milliseconds = system_milliseconds();

#ifdef TAG_BUILD
	if (game_mode != _game_mode_editor && game_mode != _game_mode_tool)
	{
		loading_globals.tag_load_structure_bsp_index = structure_bsp_index;
		csstrnzcpy(loading_globals.tag_load_name, map_or_bsp_name, NUMBEROF(loading_globals.tag_load_name));
		loading_globals.tag_load_progress_start_milliseconds = system_milliseconds();
		loading_globals.tag_load_progress_last_render_milliseconds = 0;
		previous_tag_load_progress_callback = tag_set_progress_callback(main_tag_load_progress);
	}
#endif
}

void main_tag_load_end(void)
{
	match_assert(THIS_FILE, 646, loading_globals.tag_load_in_progress);

#ifdef TAG_BUILD
	tag_set_progress_callback(previous_tag_load_progress_callback);
	previous_tag_load_progress_callback = NULL;
#endif

	if (false)
	{
		long delta_in_milliseconds = system_milliseconds() - loading_globals.tag_load_start_milliseconds;

		match_assert(THIS_FILE, 658, 1000 == k_milliseconds_per_second);
		error(_error_delayed, c_string_resource(2273).c_str(), delta_in_milliseconds / 1000, delta_in_milliseconds / 100 % 10, delta_in_milliseconds / 10 % 10, delta_in_milliseconds % 10);
	}

	loading_globals.tag_load_in_progress = false;
}

#ifdef TAG_BUILD

static void main_loading_progress_new(wchar_t const *description, void *user_data)
{
	csnzprintf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"%s...", description);
	loading_globals.progress_valid = true;
	main_loading_progress_render();
}

static void main_loading_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data)
{
	csnzprintf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"%s... %.3f%%", description, progress);

	if (optional_description)
	{
		csnzappendf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"|n    %s", optional_description);
	}

	main_loading_progress_render();
}

static void main_loading_progress_done(wchar_t const *description, void *user_data)
{
	match_assert(THIS_FILE, 774, loading_globals.progress_valid);

	csnzprintf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"%s... done", description);
	main_loading_progress_render();
	loading_globals.progress_valid = false;
}

#else

static void main_loading_progress_new(char const *description, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s...", description);
	loading_globals.progress_valid = true;
	main_loading_progress_render();
}

static void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... %2d%%", description, progress);

	if (optional_description)
	{
		csnzappendf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "|n    %s", optional_description);
	}

	main_loading_progress_render();
}

static void main_loading_progress_done(char const *description, void *user_data)
{
	match_assert(THIS_FILE, 774, loading_globals.progress_valid);

	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... done", description);
	main_loading_progress_render();
	loading_globals.progress_valid = false;
}

#endif

static void main_loading_progress_render(void)
{
	unsigned long now = system_milliseconds();

	if (game_in_progress() || disable_progress_screen)
	{
		/* the game renders itself */
	}
	else if (now >= loading_globals.progress_last_render_milliseconds + k_loading_progress_render_interval_milliseconds &&
		loading_globals.progress_valid &&
		!loading_globals.tag_load_in_progress)
	{
#ifdef TAG_BUILD
		char utf8_progress_string[256];

		wchar_string_to_utf8_string(loading_globals.progress_string, (utf8 *)utf8_progress_string, sizeof(utf8_progress_string));
		main_loop_pregame(_main_pregame_frame_loading_debug, utf8_progress_string);
#else
		main_loop_pregame(_main_pregame_frame_loading_debug, loading_globals.progress_string);
#endif
		loading_globals.progress_last_render_milliseconds = now;
	}
}

#ifdef TAG_BUILD
static void main_tag_load_progress(unsigned long group_tag, char const *tag_name)
{
	unsigned long milliseconds = system_milliseconds();

	if (milliseconds >= loading_globals.tag_load_progress_last_render_milliseconds + k_tag_load_progress_render_interval_milliseconds ||
		group_tag == SCENARIO_GROUP_TAG ||
		group_tag == STRUCTURE_BSP_TAG ||
		group_tag == STRUCTURE_LIGHTMAP_TAG)
	{
		tag_group const *group = tag_group_get(group_tag);
		char textbuf[k_tag_load_progress_text_length];

		if (loading_globals.tag_load_structure_bsp_index == NONE)
		{
			csnzprintf(textbuf, sizeof(textbuf), "|nloading scenario %s...|n%s.%s", loading_globals.tag_load_name, tag_name, group == NULL ? "unknown" : group->name);
		}
		else
		{
			csnzprintf(textbuf, sizeof(textbuf), "|nloading BSP #%d %s...|n%s.%s", loading_globals.tag_load_structure_bsp_index, loading_globals.tag_load_name, tag_name, group == NULL ? "unknown" : group->name);
		}
		csnzappendf(textbuf, sizeof(textbuf), "|n|n%s", error_get());

		main_loop_pregame(_main_pregame_frame_loading_debug, textbuf);
		loading_globals.tag_load_progress_last_render_milliseconds = milliseconds;
	}

	if (previous_tag_load_progress_callback)
	{
		previous_tag_load_progress_callback(group_tag, tag_name);
	}

	main_loaded_tag_count++;
}
#endif
