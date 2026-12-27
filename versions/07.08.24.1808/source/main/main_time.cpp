/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_time.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"

#include <stdio.h>
#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\main\\main_time.cpp"

enum
{
	k_main_time_default_vblank_rate = 60
};

/* ---------- types */

/* Vblank intervals are the number of vertical blanks that a frame stays on the screen. */
struct s_main_time_globals
{
	bool temporary_throttle_control;
	bool temporary_throttle;
	bool always_throttled; /* the names of this member and of the next bool are guesses */
	long last_game_time;
	__int64 last_milliseconds;
	bool reset;
	__int64 last_vblank_index;
	__int64 last_initial_vblank_index;
	__int64 last_achieved_vblank_index;
	__int64 last_present_vblank_index;
};

/* ---------- prototypes */

static __int64 main_time_get_absolute_milliseconds(void);

/* ---------- globals */

real last_framerate_time = 0.0f;

static s_main_time_globals main_time_globals = { false };

bool debug_frame_rate = false;
bool display_framerate = false;
bool display_frame_deltas = false;
bool debug_disable_frame_rate_throttle = false;
bool debug_frame_rate_based_on_system_time = false;
bool debug_frame_rate_stabilization = false;
bool enable_time_profiling = false;

/* ---------- code */

void main_time_initialize(void)
{
	main_time_globals.last_milliseconds = system_milliseconds();
	main_time_globals.reset = false;
	main_time_globals.last_vblank_index = 0;
	main_time_globals.always_throttled = false;
}

void main_time_reset(void)
{
	main_time_globals.last_milliseconds = system_milliseconds();
	main_time_globals.reset = true;
}

/* the names of this function, the next one, main_time_get_elapsed_ticks, main_time_advance and main_time_set_always_throttled are guesses */
bool main_time_was_reset(void)
{
	return main_time_globals.reset;
}

void main_time_clear_reset(void)
{
	main_time_globals.reset = false;
}

long main_time_get_tick_limit_factor(void)
{
	return 8;
}

/* how many ticks the game is behind; last_framerate_time becomes the time of these ticks */
long main_time_get_elapsed_ticks(void)
{
	if (game_time_initialized())
	{
		__int64 current_milliseconds = main_time_get_absolute_milliseconds();
		real ticks_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) / (game_tick_length() * 1000.0f);
		long truncated_ticks_elapsed = (long)ticks_elapsed;

		current_milliseconds = main_time_globals.last_milliseconds + truncated_ticks_elapsed * (game_tick_length() * 1000.0f);
		last_framerate_time = (current_milliseconds - main_time_globals.last_milliseconds) / 1000.0f;

		match_assert(THIS_FILE, 184, truncated_ticks_elapsed >= 0);

		return truncated_ticks_elapsed;
	}
	else
	{
		return 1;
	}
}

real main_time_update(bool fixed_time_step, real fixed_seconds_elapsed)
{
	__int64 current_milliseconds = main_time_get_absolute_milliseconds();
	__int64 current_vblank_index = MAX(main_time_globals.last_vblank_index, main_time_globals.last_present_vblank_index);
	long current_game_time = game_in_progress() ? game_time_get() : 0;
	real seconds_elapsed;

	shell_idle();

	if (fixed_time_step)
	{
		seconds_elapsed = fixed_seconds_elapsed;
		current_milliseconds = main_time_globals.last_milliseconds + (long)(fixed_seconds_elapsed * 1000.0f);
	}
	else
	{
		current_milliseconds = main_time_get_absolute_milliseconds();
		seconds_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) / 1000.0f;
	}

	if (main_time_is_throttled())
	{
		if (game_time_initialized())
		{
			while (seconds_elapsed < game_time_until_next_tick())
			{
				long sleep_milliseconds = _tmpl_MAX<long>(real_to_long_round((game_time_until_next_tick() - seconds_elapsed) * 1000.0f), 0);

				Sleep(sleep_milliseconds);
				current_milliseconds = main_time_get_absolute_milliseconds();
				seconds_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) / 1000.0f;
			}
		}
		else
		{
			Sleep(15);
			current_milliseconds = main_time_get_absolute_milliseconds();
			seconds_elapsed = (current_milliseconds - main_time_globals.last_milliseconds) / 1000.0f;
		}
	}

	current_vblank_index = rasterizer_globals.vblank_index;

	if (movie_recording())
	{
		seconds_elapsed = movie_recording_timestep();
	}

	seconds_elapsed = PIN(seconds_elapsed, 0.0f, 10.0f);

	if (!fixed_time_step)
	{
		last_framerate_time = seconds_elapsed;
	}

	main_time_globals.last_game_time = current_game_time;
	main_time_globals.last_milliseconds = current_milliseconds;
	main_time_globals.last_vblank_index = current_vblank_index;
	main_time_globals.last_initial_vblank_index = rasterizer_globals.vblank_index;

	return seconds_elapsed;
}

__int64 main_time_get_absolute(void)
{
	return main_time_globals.last_milliseconds;
}

long main_time_get_absolute_rate(void)
{
	return 1000;
}

long main_time_get_vblank_rate(void)
{
	long vblank_rate = rasterizer_get_vblank_rate();

	if (vblank_rate <= 0)
	{
		vblank_rate = k_main_time_default_vblank_rate;
	}

	return vblank_rate;
}

long main_time_get_native_tick_rate(void)
{
	return main_time_get_vblank_rate();
}

void main_time_advance(long milliseconds)
{
	main_time_globals.last_milliseconds += milliseconds;
}

/* Extends the 32 bits of the system's clock to 64. */
static __int64 main_time_get_absolute_milliseconds(void)
{
	__int64 milliseconds = system_milliseconds();

	milliseconds = (main_time_globals.last_milliseconds & 0xffffffff00000000) | milliseconds;
	if (milliseconds < main_time_globals.last_milliseconds)
	{
		milliseconds += 0x100000000;
	}
	match_assert(THIS_FILE, 548, milliseconds>=main_time_globals.last_milliseconds);

	return milliseconds;
}

void main_time_throttle(void)
{
}

bool main_time_is_throttled(void)
{
	bool throttle = false;

	if (main_time_globals.always_throttled)
	{
		return true;
	}

	if (rasterizer_globals.device_parameters.vblank_interval == 0)
	{
		throttle = false;
	}
	else if (!game_in_progress())
	{
		throttle = false;
	}
	else if (debug_disable_frame_rate_throttle)
	{
		throttle = false;
	}
	else if (main_time_globals.temporary_throttle_control)
	{
		throttle = main_time_globals.temporary_throttle;
	}

	return throttle || (IsIconic(window_globals.hWnd) && !is_dedicated_server());
}

void main_time_set_always_throttled(bool always_throttled)
{
	main_time_globals.always_throttled = always_throttled;
}

void main_time_set_temporary_throttle(bool throttle)
{
	main_time_globals.temporary_throttle_control = true;
	main_time_globals.temporary_throttle = throttle;
}

void main_time_remove_temporary_throttle(void)
{
	main_time_globals.temporary_throttle_control = false;
}

void main_time_frame_rate_display(void)
{
	if (display_framerate)
	{
		long frame_rate = real_to_long_round(1.0f / MAX(last_framerate_time, 0.01f));
		real frame_rate_average = (real)frame_rate;
		rectangle2d bounds;
		char str[64];

		csnzprintf(str, NUMBEROF(str), "[%2.1f] %d", frame_rate_average, frame_rate);

		rasterizer_get_screen_bounds(&bounds);
		bounds.x0 = bounds.x1 - 150;
		bounds.y0 = bounds.y1 - 50;

		draw_string_set_format(_text_style_plain, _text_justification_left, 0, false);
		draw_string_set_color(frame_rate >= main_time_get_native_tick_rate() ? global_real_argb_green : global_real_argb_red);
		draw_string_set_font(_full_screen_hud_message_font);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, str);
	}
}

void main_time_frame_rate_debug(void)
{
}
