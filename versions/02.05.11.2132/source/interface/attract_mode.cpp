/*
ATTRACT_MODE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "interface/attract_mode.h"
#include "interface/user_interface_controller.h"
#include "math/random_math.h"
#include "networking/network_game_globals.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"

#include <stdio.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\attract_mode.cpp"

enum
{
	ATTRACT_MODE_COUNTDOWN = 75000,

	k_attract_mode_playback_flags =
		FLAG(_bink_playback_button_click_stops_movie_bit) |
		FLAG(_bink_playback_prevent_events_to_ui_bit) |
		FLAG(_bink_playback_dont_render_ui_bit) |
		FLAG(_bink_playback_return_to_main_menu_when_finished_bit)
};

/* The suffixes of the movies. */
enum
{
	_german = 0,
	_french,
	_spanish,
	_italian,
	_english,
	_japanese,
	_unknown,
	NUMBER_OF_SUPPORTED_LANGUAGES
};

/* ---------- globals */

static unsigned long attract_mode_timer = 0;
static char localized_movie_path[128];
static short last_attract_mode_movie = NONE;

/* ---------- public code */

bool attract_mode_should_start(void)
{
	bool should_start = false;
	bool is_main_menu = false;

	if (is_main_menu &&
		!cache_files_copy_in_progress(NULL) &&
		!network_game_is_active() &&
		!bink_playback_active())
	{
		unsigned long current_time = system_milliseconds();
		unsigned long time_of_last_event = current_time;
		unsigned long time_elapsed = current_time - MAX(attract_mode_timer, time_of_last_event);
		bool music_active = false;

		if (time_elapsed >= ATTRACT_MODE_COUNTDOWN)
		{
			should_start = true;
		}
	}

	return should_start;
}

void attract_mode_start(void)
{
	short movie;

	do
	{
		movie = _random_range(get_global_local_random_seed_address(), THIS_FILE, 89, 0, NUMBER_OF_ATTRACT_MODE_MOVIES);
		movie = PIN(movie, 0, NUMBER_OF_ATTRACT_MODE_MOVIES - 1);
	} while (movie == last_attract_mode_movie);

	last_attract_mode_movie = movie;
	bink_playback_start(attract_mode_get_localized_movie_path(movie), k_attract_mode_playback_flags);

	if (!bink_playback_active())
	{
		attract_mode_reset_timer();
	}
}

void game_end_credits_start(void)
{
	sound_stop_all();
	bink_playback_start(attract_mode_get_localized_movie_path(_bink_outro_movie), k_attract_mode_playback_flags);
}

void attract_mode_reset_timer(void)
{
	attract_mode_timer = system_milliseconds();
}

char *attract_mode_get_localized_movie_path(short movie)
{
#ifdef _XBOX
	char const *language_names[NUMBER_OF_SUPPORTED_LANGUAGES] =
	{
		"_de",
		"_fr",
		"_es",
		"_it",
		"",
		"",
		""
	};
	short attempted_languages = 0;
	short language_index;

	match_assert(THIS_FILE, 162, movie>=0 && movie<NUMBER_OF_BINK_MOVIES);

	switch (XGetLanguage())
	{
	case XC_LANGUAGE_GERMAN:
		language_index = _german;
		break;
	case XC_LANGUAGE_FRENCH:
		language_index = _french;
		break;
	case XC_LANGUAGE_SPANISH:
		language_index = _spanish;
		break;
	case XC_LANGUAGE_ITALIAN:
		language_index = _italian;
		break;
	case XC_LANGUAGE_ENGLISH:
		language_index = _english;
		break;
	case XC_LANGUAGE_JAPANESE:
		language_index = _japanese;
		break;
	default:
		language_index = _unknown;
		break;
	}

	for (;;)
	{
		file_reference movie_file;

		switch (movie)
		{
		case _bink_intro_movie:
			_snprintf(localized_movie_path, NUMBEROF(localized_movie_path), "d:\\bink\\intro%s.bik", language_names[language_index]);
			break;
		case _bink_outro_movie:
			_snprintf(localized_movie_path, NUMBEROF(localized_movie_path), "d:\\bink\\credits%s.bik", language_names[language_index]);
			break;
		case _bink_attract1_movie:
			_snprintf(localized_movie_path, NUMBEROF(localized_movie_path), "d:\\bink\\attract1%s.bik", language_names[language_index]);
			break;
		case _bink_attract2_movie:
			_snprintf(localized_movie_path, NUMBEROF(localized_movie_path), "d:\\bink\\attract2%s.bik", language_names[language_index]);
			break;
		case _bink_attract3_movie:
			_snprintf(localized_movie_path, NUMBEROF(localized_movie_path), "d:\\bink\\attract3%s.bik", language_names[language_index]);
			break;
		default:
			match_unreachable(THIS_FILE, 197);
			break;
		}

		if (file_exists(file_reference_create_from_path(&movie_file, localized_movie_path, false)))
		{
			break;
		}

		SET_FLAG(attempted_languages, language_index, true);

		for (language_index = 0; language_index < NUMBER_OF_SUPPORTED_LANGUAGES && TEST_FLAG(attempted_languages, language_index); language_index++)
		{
		}

		if (language_index == NUMBER_OF_SUPPORTED_LANGUAGES)
		{
			error(_error_silent, "unable to locate any movie for movie #%d (checked for all possible language variations)", movie);
			localized_movie_path[0] = 0;
			break;
		}
	}
#endif

	return localized_movie_path;
}
