/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/loading.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\main\\loading.cpp"

enum
{
	k_milliseconds_per_second = 1000,
	k_loading_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_text_length = 24576
};

/* ---------- types */

struct s_main_loading_action
{
	char const *map_name;
	e_cache_file_load_action action;
	bool start_only;
};

struct s_loading_globals
{
	char const *blocking_map_name;
	bool tag_load_in_progress;
	unsigned long tag_load_start_milliseconds;
#ifdef TAG_BUILD
	long tag_load_structure_bsp_index;
	char tag_load_name[256];
	unsigned long tag_load_progress_start_milliseconds;
	unsigned long tag_load_progress_last_render_milliseconds;
#endif
	bool progress_valid;
	char progress_string[256];
	unsigned long progress_last_render_milliseconds;
};

/* ---------- prototypes */

#ifndef TAG_BUILD
static bool main_loading_get_action(s_main_loading_action *out_action);
#endif
static char const *get_next_scenario_path(void);
static void main_loading_progress_new(char const *description, void *user_data);
static void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data);
static void main_loading_progress_done(char const *description, void *user_data);
static void main_loading_progress_render(void);
#ifdef TAG_BUILD
static void main_tag_load_progress(unsigned long group_tag, char const *tag_name);
#endif

/* ---------- globals */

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
	bool have_action = main_loading_get_action(&action);

	if (have_action)
	{
		if (action.start_only)
		{
			cache_files_copy_map_start_only(action.map_name, action.action);
		}
		else
		{
			cache_files_copy_map(action.map_name, action.action);
		}
	}
#endif
}

#ifdef TAG_BUILD
bool main_loading_get_action(s_main_loading_action *out_action)
{
	return false;
}
#else
static bool main_loading_get_action(s_main_loading_action *out_action)
{
	scenario const *scenario = global_scenario_try_and_get();
	bool desire_introduction = user_interface_get_last_campaign_level() == _map_id_first;
	bool level_loaded = scenario != NULL;
	bool main_menu_loaded = false;
	bool solo_level_loaded = false;
	e_cache_file_status introduction_status = cache_files_get_file_status(k_introduction_scenario_tag);
	s_main_loading_action action;

	{
		e_campaign_id lifecycle_campaign;
		e_map_id lifecycle_map;

		if (user_interface_game_settings_get_map(&lifecycle_campaign, &lifecycle_map))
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

	if (cache_files_get_file_status(k_main_menu_scenario_tag) == _cache_file_not_loaded)
	{
		action.map_name = k_main_menu_scenario_tag;
		action.action = _cache_file_load_action_precache_main_menu;
	}
	else if (cache_files_get_file_status(k_multiplayer_shared_scenario_tag) == _cache_file_not_loaded)
	{
		action.map_name = k_multiplayer_shared_scenario_tag;
		action.action = _cache_file_load_action_precache_multiplayer_shared_level;
	}
	else if ((main_menu_loaded || !level_loaded) && desire_introduction && (introduction_status == _cache_file_not_loaded || introduction_status == _cache_file_pending))
	{
		action.map_name = k_introduction_scenario_tag;
		action.action = _cache_file_load_action_introduction;
	}
	else if (main_menu_loaded && !desire_introduction && cache_files_get_load_action(k_introduction_scenario_tag) == _cache_file_load_action_introduction)
	{
		action.start_only = false;
		action.map_name = k_introduction_scenario_tag;
		action.action = _cache_file_load_action_precache_level;
	}
	else if (cache_files_get_file_status(k_single_player_shared_scenario_tag) == _cache_file_not_loaded)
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

bool main_loading_is_idle(void)
{
#ifdef TAG_BUILD
	return true;
#else
	bool idle = true;

	if (cache_files_copy_in_progress())
	{
		idle = false;
	}

	return idle;
#endif
}

void main_loading_dispose(void)
{
	loading_globals.progress_valid = false;
	progress_set_default_callbacks(NULL);
}

bool main_load_map(char const *map_name, e_map_load_type map_load_type)
{
#ifdef TAG_BUILD
	return true;
#else
	bool success = true;
	e_cache_file_status map_file_status = cache_files_get_file_status(map_name);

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
			match_unreachable(THIS_FILE, 325);
			break;
		}

		if (cache_files_get_load_action(map_name) < action)
		{
			cache_files_copy_map(map_name, action);
		}

		if (blocking_load)
		{
			e_cache_file_status status;

			loading_globals.blocking_map_name = map_name;
			main_kick_startup_masking_sequence(true);

			do
			{
				real progress = cache_files_individual_map_progress(map_name);

				main_loading_idle();
				cache_files_copy_map_start_only(map_name, action);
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

				status = cache_files_get_file_status(map_name);
			} while (status == _cache_file_loading || status == _cache_file_pending || status == _cache_file_not_loaded);

			bink_notify_load_masking_complete();

			while (bink_playback_active())
			{
				input_update();
				bink_playback_update();
				main_loop_pregame(_main_pregame_frame_normal, NULL);
			}

			loading_globals.blocking_map_name = NULL;
			map_file_status = cache_files_get_file_status(map_name);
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
			match_assert(THIS_FILE, 393, map_file_status==_cache_file_loaded);
		}
	}

	return success;
#endif
}

e_map_load_status main_load_map_status(char const *map_name)
{
#ifdef TAG_BUILD
	return _map_load_status_loaded;
#else
	e_map_load_status status = _map_load_status_none;

	switch (cache_files_get_file_status(map_name))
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
		match_unreachable(THIS_FILE, 427);
		break;
	}

	return status;
#endif
}

bool main_load_next_map_loading(void)
{
	bool next_map_loading = false;
	char const *next_map_path = get_next_scenario_path();

	if (next_map_path)
	{
		switch (main_load_map_status(next_map_path))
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

bool main_blocking_load_in_progress(real *progress)
{
#ifdef TAG_BUILD
	if (progress)
	{
		*progress = 1.0f;
	}

	return false;
#else
	bool blocking_load_in_progress = false;

	if (progress)
	{
		*progress = 1.0f;
	}

	if (loading_globals.blocking_map_name)
	{
		e_cache_file_status status = cache_files_get_file_status(loading_globals.blocking_map_name);
		bool done = status == _cache_file_loaded || status == _cache_file_failed_to_load;

		if (!done)
		{
			if (progress)
			{
				*progress = cache_files_individual_map_progress(loading_globals.blocking_map_name);
			}

			blocking_load_in_progress = true;
		}
	}

	return blocking_load_in_progress;
#endif
}

void main_tag_load_begin(long game_mode, long structure_bsp_index, char const *map_or_bsp_name)
{
	match_assert(THIS_FILE, 497, map_or_bsp_name);
	match_assert(THIS_FILE, 498, !loading_globals.tag_load_in_progress);

	tag_load_missing_tags_reset();
	loading_globals.tag_load_in_progress = true;
	loading_globals.tag_load_start_milliseconds = system_milliseconds();

#ifdef TAG_BUILD
	if (game_mode != _game_mode_editor && game_mode != _game_mode_tool)
	{
		loading_globals.tag_load_structure_bsp_index = structure_bsp_index;
		csstrnzcpy(loading_globals.tag_load_name, map_or_bsp_name, sizeof(loading_globals.tag_load_name));
		loading_globals.tag_load_progress_start_milliseconds = system_milliseconds();
		loading_globals.tag_load_progress_last_render_milliseconds = 0;
		previous_tag_load_progress_callback = tag_set_progress_callback(main_tag_load_progress);
	}
#endif
}

void main_tag_load_end(void)
{
	match_assert(THIS_FILE, 522, loading_globals.tag_load_in_progress);

#ifdef TAG_BUILD
	tag_set_progress_callback(previous_tag_load_progress_callback);
	previous_tag_load_progress_callback = NULL;
#endif

	if (false)
	{
		long delta_in_milliseconds = system_milliseconds() - loading_globals.tag_load_start_milliseconds;

		match_assert(THIS_FILE, 534, 1000 == k_milliseconds_per_second);
		error(_error_delayed, "map loaded in %d.%d%d%d seconds", delta_in_milliseconds / 1000, delta_in_milliseconds / 100 % 10, delta_in_milliseconds / 10 % 10, delta_in_milliseconds % 10);
	}

	loading_globals.tag_load_in_progress = false;
}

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
	match_assert(THIS_FILE, 629, loading_globals.progress_valid);

	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... done", description);
	main_loading_progress_render();
	loading_globals.progress_valid = false;
}

static void main_loading_progress_render(void)
{
	unsigned long now = system_milliseconds();

	if (game_in_progress())
	{
		/* the game renders itself */
	}
	else if (!disable_progress_screen &&
		now >= loading_globals.progress_last_render_milliseconds + k_loading_progress_render_interval_milliseconds &&
		loading_globals.progress_valid &&
		!loading_globals.tag_load_in_progress)
	{
		main_loop_pregame(_main_pregame_frame_loading_debug, loading_globals.progress_string);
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
		char textbuf[k_tag_load_progress_text_length];
		tag_group const *group = tag_group_get(group_tag);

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
}
#endif
