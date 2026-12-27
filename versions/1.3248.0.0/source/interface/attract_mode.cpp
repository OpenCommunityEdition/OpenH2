#include "mcc/vista.h"

/*
ATTRACT_MODE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "interface/attract_mode.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "main/loading.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\attract_mode.cpp"

enum
{
	k_default_attract_mode_countdown_length_seconds = 75,
	k_bink_movie_refresh_rate = 60
};

#define k_movie_path_format "movie\\%s_%d.wmv"

/* ---------- globals */

static dword g_attract_mode_countdown_timer = 0;
static bool g_should_music_be_playing = true;
static dword g_attract_mode_countdown_length = k_default_attract_mode_countdown_length_seconds * 1000;

/* ---------- public code */

bool attract_mode_should_start()
{
	bool start_attract_mode = false;

	if (game_in_progress() && game_is_ui_shell() && main_loading_is_idle() && !user_interface_squad_exists() && !bink_playback_active())
	{
		dword now = user_interface_milliseconds();
		dword time_of_last_event = user_interface_milliseconds_at_last_event();
		dword elapsed_time = now - MAX(g_attract_mode_countdown_timer, time_of_last_event);
		bool is_main_menu =
			user_interface_get_current_driving_screen() == _screen_press_start_introduction ||
			user_interface_get_current_driving_screen() == _screen_main_menu;

		g_should_music_be_playing = true;

		if (elapsed_time >= g_attract_mode_countdown_length && is_main_menu)
		{
			start_attract_mode = true;
		}
	}

	return start_attract_mode;
}

void attract_mode_reset_timer()
{
	g_attract_mode_countdown_timer = user_interface_milliseconds();
}

void attract_mode_start()
{
	/* the version for Windows has no attract movie */
}

void attract_mode_set_countdown_length(long countdown_length)
{
	g_attract_mode_countdown_length = countdown_length * 1000;
}

bool attract_mode_should_music_be_playing()
{
	return g_should_music_be_playing;
}
