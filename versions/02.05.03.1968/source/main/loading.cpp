/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "main/console.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_render.h"
#include "math/real_math.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "cseries/cseries_platform.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\loading.cpp"

#define MILLISECONDS_PER_SECOND 1000

#ifdef TAG_BUILD
enum
{
	MAXIMUM_LOADING_MAP_NAME_LENGTH = 256,
	MAXIMUM_LOADING_TEXT_LENGTH = 1024,
	MILLISECONDS_PER_LOADING_FRAME = 100
};
#endif

/* ---------- types */

struct s_loading_globals
{
	char const *blocking_map_name;
	unsigned long tag_load_start_milliseconds;
#ifdef TAG_BUILD
	char map_name[MAXIMUM_LOADING_MAP_NAME_LENGTH];
	long loading_screen_index;
	unsigned long loading_screen_start_milliseconds;
	unsigned long last_frame_milliseconds;
	short frame_index;
#endif
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static void main_tag_load_progress(char const *tag_name);
#endif

/* ---------- globals */

static s_loading_globals loading_globals;

/* ---------- code */

bool main_load_map(char const *map_name, level_loading_options loading_options)
{
#ifdef TAG_BUILD
	return true;
#else
	bool success = true;
	bool blocking = loading_options == _level_loading_blocking;
	cache_file_status map_file_status = cache_files_get_file_status(map_name);

	if (map_file_status != _cache_file_loaded && map_file_status != _cache_file_failed_to_load)
	{
		console_printf("precaching '%s'", map_name);

		if (map_file_status != _cache_file_loading)
		{
			cache_files_copy_start(map_name, loading_options == _level_loading_precache ? _cache_file_priority_background : _cache_file_priority_blocking);
		}

		cache_files_copy_set_priority(blocking);

		if (blocking)
		{
			loading_globals.blocking_map_name = map_name;
			rasterizer_progress_bar_begin(global_scenario_index != NONE);

			do
			{
				cache_files_copy_do_work();
				SwitchToThread();
				main_loop_pregame_render();
			} while (cache_files_get_file_status(map_name) == _cache_file_loading);

			rasterizer_progress_bar_end();
			loading_globals.blocking_map_name = NULL;
			map_file_status = cache_files_get_file_status(map_name);
		}
	}

	if (blocking)
	{
		if (map_file_status == _cache_file_failed_to_load)
		{
			error(_error_delayed, "");
			error(_error_delayed, "CACHE FILE FAILED TO LOAD: %s", map_name);
			success = false;
		}
		else
		{
			match_assert(THIS_FILE, 110, map_file_status==_cache_file_loaded);
		}
	}

	return success;
#endif
}

void rasterizer_progress_bar_begin(bool in_game)
{
}

void rasterizer_progress_bar_end(void)
{
}

bool main_blocking_load_in_progress(real *progress)
{
#ifdef TAG_BUILD
	return false;
#else
	return loading_globals.blocking_map_name &&
		cache_files_get_file_status(loading_globals.blocking_map_name) == _cache_file_loading &&
		cache_files_copy_in_progress(progress);
#endif
}

void main_tag_load_begin(long game_mode, char const *map_name)
{
	match_assert(THIS_FILE, 142, map_name);

	tag_load_missing_tags_reset();
	loading_globals.tag_load_start_milliseconds = system_milliseconds();

#ifdef TAG_BUILD
	if (game_mode != _game_mode_tool)
	{
		csstrnzcpy(loading_globals.map_name, map_name, sizeof(loading_globals.map_name));
		loading_globals.loading_screen_index = tag_load(BITMAP_GROUP_TAG, "globals\\loading_screen", FLAG(_tag_load_fail_silently_bit));
		loading_globals.loading_screen_start_milliseconds = system_milliseconds();
		loading_globals.last_frame_milliseconds = 0;
		loading_globals.frame_index = 0;
		tag_set_progress_callback(main_tag_load_progress);
	}
#endif
}

void main_tag_load_end(void)
{
#ifdef TAG_BUILD
	tag_set_progress_callback(NULL);
#endif

	if (false)
	{
		long delta_in_milliseconds = system_milliseconds() - loading_globals.tag_load_start_milliseconds;

		match_vassert(THIS_FILE, 174, 1000 == MILLISECONDS_PER_SECOND, "1000 == MILLISECONDS_PER_SECOND");
		error(_error_log, "map loaded in %d.%d%d%d seconds", delta_in_milliseconds / 1000, delta_in_milliseconds / 100 % 10, delta_in_milliseconds / 10 % 10, delta_in_milliseconds % 10);
	}
}

/* ---------- private code */

#ifdef TAG_BUILD
static void main_tag_load_progress(char const *tag_name)
{
	unsigned long milliseconds = system_milliseconds();

	if (milliseconds >= loading_globals.last_frame_milliseconds + MILLISECONDS_PER_LOADING_FRAME)
	{
		char textbuf[MAXIMUM_LOADING_TEXT_LENGTH];

		_snprintf(textbuf, sizeof(textbuf), "|nloading %s...|n%s", loading_globals.map_name, tag_name);
		main_render_blank_frame(_main_blank_frame_normal, textbuf, loading_globals.loading_screen_index, loading_globals.frame_index);
		render_frame_present(NULL);
		loading_globals.last_frame_milliseconds = milliseconds;
		loading_globals.frame_index = (loading_globals.frame_index + 1) % SHORT_MAX;
	}
}
#endif
