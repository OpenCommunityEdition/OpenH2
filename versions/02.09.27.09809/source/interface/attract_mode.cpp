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
#include "sound/sound_manager.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\attract_mode.cpp"

enum
{
	k_default_attract_mode_countdown_length_seconds = 75,
	k_attract_mode_movie_count = 1,
	k_bink_movie_refresh_rate = 60
};

#ifdef _XBOX
#define k_movie_path_format "d:\\bink\\%s_%d.bik"
#else
#define k_movie_path_format "bink\\%s_%d.bik"
#endif

/* ---------- globals */

static dword g_attract_mode_countdown_timer = 0;
static bool g_should_music_be_playing = true;
static dword g_attract_mode_countdown_length = k_default_attract_mode_countdown_length_seconds * 1000;

/* ---------- public code */

bool attract_mode_should_start()
{
	bool start_attract_mode = false;
	bool at_main_menu = game_in_progress() && game_is_ui_shell();
	bool is_main_menu;

	if (at_main_menu && main_loading_is_idle() && !user_interface_squad_exists() && !bink_playback_active())
	{
		dword now = user_interface_milliseconds();
		dword time_of_last_event = user_interface_milliseconds_at_last_event();
		dword elapsed_time = now - MAX(g_attract_mode_countdown_timer, time_of_last_event);
		is_main_menu =
			user_interface_get_current_driving_screen() == _screen_press_start_introduction ||
			user_interface_get_current_driving_screen() == _screen_main_menu;

		if (elapsed_time >= g_attract_mode_countdown_length - user_interface_get_main_menu_music_fade_time_milliseconds()
			&& is_main_menu)
		{
			g_should_music_be_playing = false;
		}
		else
		{
			g_should_music_be_playing = true;
		}

		if (elapsed_time >= g_attract_mode_countdown_length && is_main_menu)
		{
			start_attract_mode = true;
		}
	}

	return start_attract_mode;
}

bool attract_mode_should_music_be_playing()
{
	return g_should_music_be_playing;
}

void attract_mode_set_countdown_length(long countdown_length)
{
	g_attract_mode_countdown_length = countdown_length * 1000;
}

void attract_mode_start()
{
	static e_movie_type last_attract_movie = k_no_movie;

	e_movie_type next_attract_movie;
	if (last_attract_movie == k_no_movie)
	{
		next_attract_movie = (e_movie_type)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 91, 0, k_attract_mode_movie_count);
	}
	else
	{
		long increment = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 95, 0, k_attract_mode_movie_count - 1);
		next_attract_movie = (e_movie_type)((last_attract_movie + increment) % k_attract_mode_movie_count);
	}

	if (next_attract_movie < _bink_attract_movie || next_attract_movie >= k_attract_mode_movie_count)
	{
		error(_error_silent, "selected invalid attract mode movie");
		next_attract_movie = _bink_attract_movie;
	}

	{
		c_static_string<256> movie_path;
		if (attract_mode_get_built_in_movie_path(next_attract_movie, &movie_path))
		{
			bink_playback_start(movie_path, FLAG(_bink_playback_button_click_stops_movie_bit) | FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit));
		}
	}

	if (!bink_playback_active())
	{
		attract_mode_reset_timer();
	}
}

void game_end_credits_start()
{
	sound_stop_all(0);

	c_static_string<256> movie_path;
	if (attract_mode_get_built_in_movie_path(_bink_outro_movie, &movie_path))
	{
		bink_playback_start(
			movie_path,
			FLAG(_bink_playback_button_click_stops_movie_bit) | FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit) | FLAG(_bink_playback_return_to_main_menu_when_finished_bit));
	}
}

void attract_mode_reset_timer()
{
	g_attract_mode_countdown_timer = user_interface_milliseconds();
}

bool attract_mode_get_built_in_movie_path(e_movie_type movie, c_static_string<256> *out_fullpath)
{
	bool success = false;

	match_assert(THIS_FILE, 158, movie>=0 && movie<k_bink_movie_count);
	match_assert(THIS_FILE, 159, out_fullpath);

	switch (movie)
	{
	case _bink_intro_movie:
		success = attract_mode_get_movie_path("intro", out_fullpath);
		break;

	case _bink_outro_movie:
		success = attract_mode_get_movie_path("credits", out_fullpath);
		break;

	case _bink_attract_movie:
		success = attract_mode_get_movie_path("attract", out_fullpath);
		break;

	default:
		match_unreachable(THIS_FILE, 173);
		break;
	}

	return success;
}

bool attract_mode_get_movie_path(char const *movie_name, c_static_string<256> *out_fullpath)
{
	match_assert(THIS_FILE, 184, out_fullpath);
	match_assert(THIS_FILE, 185, movie_name);

	bool success = true;
	out_fullpath->print(k_movie_path_format, movie_name, k_bink_movie_refresh_rate);

	if (success)
	{
		s_file_reference movie_file;
		if (!file_exists(file_reference_create_from_path(&movie_file, *out_fullpath, false)))
		{
			error(_error_delayed, "bink movie '%s' does not exist", out_fullpath->get_string());
			success = false;
		}
	}

	return true;
}
