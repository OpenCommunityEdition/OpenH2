#include "mcc/vista.h"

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

#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\loading.cpp"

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
	wchar_t const *blocking_map_name;
	bool tag_load_in_progress;
	unsigned long tag_load_start_milliseconds;
	bool progress_valid;
	char progress_string[256];
	unsigned long progress_last_render_milliseconds;
};

/* ---------- prototypes */

char const *get_next_scenario_path(void);

/* in interface/user_interface_networking.cpp */
struct s_halo_guid;
bool user_interface_game_settings_get_map(s_halo_guid *campaign_id, s_halo_guid *map_id, s_map_id const **custom_map_id);
void main_loading_progress_new(char const *description, void *user_data);
void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data);
void main_loading_progress_done(char const *description, void *user_data);
static void main_loading_progress_render(void);

/* ---------- globals */

long main_loaded_tag_count; /* sapien's loading window reads it */
static s_loading_globals loading_globals;

bool disable_progress_screen;

/* ---------- code */

void main_loading_initialize(void)
{
	progress_callbacks callbacks = {};
	callbacks.new_proc = main_loading_progress_new;
	callbacks.update_proc = main_loading_progress_update;
	callbacks.done_proc = main_loading_progress_done;
	progress_set_default_callbacks(&callbacks);

	loading_globals.progress_valid = false;
}

void main_loading_idle(void)
{
}

bool main_loading_is_idle(void)
{
	return true;
}

void main_loading_dispose(void)
{
	loading_globals.progress_valid = false;
	progress_set_default_callbacks(NULL);
}

bool main_load_map(wchar_t const *map_name, e_map_load_type map_load_type)
{
	bool success = true;

	char utf8_map_name[MAX_PATH];
	e_cache_file_status map_file_status;

	if (!WideCharToMultiByte(CP_UTF8, 0, map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 229, false);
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
			match_unreachable(THIS_FILE, 255);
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
			match_assert(THIS_FILE, 331, map_file_status==_cache_file_loaded);
		}
	}

	return success;
}

e_map_load_status main_load_map_status_secure(s_map_id const *map_id)
{
	e_map_load_status status = _map_load_status_none;

	switch (cache_files_get_secure_file_status(map_id))
	{
	case _cache_file_loaded:
		status = _map_load_status_loaded;
		break;
	case _cache_file_failed_to_load:
		status = _map_load_status_failed_to_load;
		break;
	default:
		match_unreachable(THIS_FILE, 356);
		break;
	}

	return status;
}

e_map_load_status main_load_map_status(wchar_t const *map_name)
{
	e_map_load_status status = _map_load_status_none;

	char utf8_map_name[MAX_PATH];

	if (!WideCharToMultiByte(CP_UTF8, 0, map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 377, false);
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
		match_unreachable(THIS_FILE, 399);
		break;
	}

	return status;
}

bool main_blocking_load_in_progress(real *progress)
{
	bool blocking_load_in_progress = false;

	if (progress)
	{
		*progress = 1.0f;
	}

	if (loading_globals.blocking_map_name)
	{
		char utf8_map_name[MAX_PATH];
		e_cache_file_status status;
		bool done;

		if (!WideCharToMultiByte(CP_UTF8, 0, loading_globals.blocking_map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
		{
			match_assert(THIS_FILE, 455, false);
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

	return blocking_load_in_progress;
}

void main_tag_load_begin(long game_mode, long structure_bsp_index, wchar_t const *map_or_bsp_name)
{
	match_assert(THIS_FILE, 480, map_or_bsp_name);
	match_assert(THIS_FILE, 481, !loading_globals.tag_load_in_progress);

	tag_load_missing_tags_reset();
	loading_globals.tag_load_in_progress = true;
	loading_globals.tag_load_start_milliseconds = system_milliseconds();

}

void main_tag_load_end(void)
{
	match_assert(THIS_FILE, 505, loading_globals.tag_load_in_progress);

	if (false)
	{
		long delta_in_milliseconds = system_milliseconds() - loading_globals.tag_load_start_milliseconds;

		match_assert(THIS_FILE, 658, 1000 == k_milliseconds_per_second);
		error(_error_delayed, c_string_resource(2273).c_str(), delta_in_milliseconds / 1000, delta_in_milliseconds / 100 % 10, delta_in_milliseconds / 10 % 10, delta_in_milliseconds % 10);
	}

	loading_globals.tag_load_in_progress = false;
}

void main_loading_progress_new(char const *description, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s...", description);
	loading_globals.progress_valid = true;
	main_loading_progress_render();
}

void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... %2d%%", description, progress);

	if (optional_description)
	{
		csnzappendf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "|n    %s", optional_description);
	}

	main_loading_progress_render();
}

void main_loading_progress_done(char const *description, void *user_data)
{
	match_assert(THIS_FILE, 635, loading_globals.progress_valid);

	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... done", description);
	main_loading_progress_render();
	loading_globals.progress_valid = false;
}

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
		main_loop_pregame(_main_pregame_frame_loading_debug, loading_globals.progress_string);
		loading_globals.progress_last_render_milliseconds = now;
	}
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
			match_assert(THIS_FILE, 420, false);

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
